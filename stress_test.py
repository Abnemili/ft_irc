#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Heavy stress / conformance test harness for ft_irc (42 project).

It builds the server, launches it on a free port, and hammers it with the
kinds of things an evaluator (or a real IRC client) will do:

  * registration in every packet-fragmentation shape (byte-by-byte, split
    across \\r\\n, several commands batched in one send)
  * PRIVMSG relay to channels and to nicks
  * every channel MODE the subject requires: i, t, k, l, o
  * KICK / INVITE / TOPIC operator commands
  * NICK change while inside a channel  (classic server-hang trap)
  * message flooding
  * hundreds of concurrent clients
  * a connect/disconnect storm with file-descriptor-leak detection
  * garbage / malformed / oversized input
  * a slow reader that never drains its socket

The server is single-threaded, so a hang or crash in any handler takes the
whole process down. After each group we run a liveness probe (fresh client
must be able to register within a few seconds); if the server is dead or
wedged we flag it and restart so the remaining tests still run.

Standard library only. Linux (uses /proc/<pid>/fd for the leak check).

Usage:
    python3 stress_test.py [--binary ./ircserv] [--password test] [--no-build]
Exit code is 0 only if there are no CRITICAL failures.
"""

import argparse
import os
import signal
import socket
import subprocess
import sys
import threading
import time

HOST = "127.0.0.1"
CRIT = "CRITICAL"
WARN = "WARN"

# ---------------------------------------------------------------------------
# small utilities
# ---------------------------------------------------------------------------

_nick_counter = [0]
def uniq_nick(prefix):
    """Return a unique nick <= 9 chars (server rejects longer)."""
    _nick_counter[0] += 1
    n = prefix + str(_nick_counter[0])
    return n[:9]

def free_port():
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind((HOST, 0))
    port = s.getsockname()[1]
    s.close()
    return port


class IRCClient(object):
    """Minimal, timeout-guarded IRC client. Never blocks forever."""

    def __init__(self, host, port, connect_timeout=5.0):
        self.sock = socket.create_connection((host, port), timeout=connect_timeout)
        self.sock.settimeout(0.3)
        self.buf = ""

    def send(self, data):
        if isinstance(data, str):
            data = data.encode()
        self.sock.sendall(data)

    def _pump(self, deadline):
        while time.monotonic() < deadline:
            try:
                data = self.sock.recv(8192)
                if not data:
                    return False  # peer closed
                self.buf += data.decode(errors="replace")
            except socket.timeout:
                return True
            except OSError:
                return False
        return True

    def recv_until(self, needle, timeout=3.0):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if needle in self.buf:
                return True
            self._pump(min(deadline, time.monotonic() + 0.3))
        return needle in self.buf

    def drain(self, timeout=0.5):
        deadline = time.monotonic() + timeout
        self._pump(deadline)

    def register(self, nick, password, timeout=5.0):
        self.send("PASS %s\r\n" % password)
        self.send("NICK %s\r\n" % nick)
        self.send("USER %s 0 * :%s\r\n" % (nick, nick))
        return self.recv_until("001", timeout=timeout)

    def close(self):
        try:
            self.sock.close()
        except OSError:
            pass


class ServerProc(object):
    def __init__(self, binary, password, logpath):
        self.binary = binary
        self.password = password
        self.logpath = logpath
        self.proc = None
        self.port = None
        self._log = None

    def start(self):
        self.port = free_port()
        self._log = open(self.logpath, "ab")
        self._log.write(("\n===== server start on port %d =====\n" % self.port).encode())
        self._log.flush()
        self.proc = subprocess.Popen(
            [self.binary, str(self.port), self.password],
            stdout=self._log, stderr=self._log,
        )
        for _ in range(60):
            if self.proc.poll() is not None:
                return False
            try:
                s = socket.create_connection((HOST, self.port), timeout=0.5)
                s.close()
                return True
            except OSError:
                time.sleep(0.1)
        return False

    def alive(self):
        return self.proc is not None and self.proc.poll() is None

    def fd_count(self):
        try:
            return len(os.listdir("/proc/%d/fd" % self.proc.pid))
        except OSError:
            return -1

    def stop(self):
        if self.proc and self.proc.poll() is None:
            try:
                self.proc.send_signal(signal.SIGKILL)  # SIGINT can't break a hung loop
                self.proc.wait(timeout=3)
            except Exception:
                pass
        if self._log:
            self._log.close()
            self._log = None

    def restart(self):
        self.stop()
        return self.start()


def check_alive(server, timeout=5.0):
    """Fresh client must connect + register. Distinguishes crash from hang."""
    if not server.alive():
        return False, "process exited (crash / abort)"
    try:
        c = IRCClient(HOST, server.port, connect_timeout=timeout)
    except OSError as e:
        return False, "cannot open new connection (accept loop wedged): %s" % e
    try:
        ok = c.register(uniq_nick("lv"), server.password, timeout=timeout)
    finally:
        c.close()
    if not ok:
        return False, "connected but no 001 within %.0fs (handler hung)" % timeout
    return True, "responsive"


def ensure_healthy(results, server, where):
    ok, detail = check_alive(server)
    if not ok:
        # already recorded by the offending test; just recover
        server.restart()
        return False
    return True


# ---------------------------------------------------------------------------
# test groups  -- each returns a list of (name, passed, severity, detail)
# ---------------------------------------------------------------------------

def t_build(binary_dir, results):
    p = subprocess.run(["make", "-C", binary_dir, "re"],
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    out = p.stdout.decode(errors="replace")
    warned = ("warning:" in out.lower()) or ("error:" in out.lower())
    if p.returncode != 0:
        results.append(("build", False, CRIT, "make re failed:\n" + out[-2000:]))
    elif warned:
        results.append(("build", False, CRIT, "build emitted warnings/errors:\n" + out[-2000:]))
    else:
        results.append(("build", True, CRIT, "clean build with -Wall -Wextra -Werror -std=c++98"))


def t_registration(server, results):
    pw = server.password
    # happy path
    c = IRCClient(HOST, server.port)
    ok = c.register(uniq_nick("reg"), pw)
    results.append(("register_ok", ok, CRIT,
                    "PASS/NICK/USER -> 001 welcome" if ok else "no 001 welcome received"))
    c.close()

    # wrong password must be rejected (464) and must NOT register
    c = IRCClient(HOST, server.port)
    c.send("PASS wrong_%s\r\n" % pw)
    c.send("NICK %s\r\n" % uniq_nick("bad"))
    c.send("USER x 0 * :x\r\n")
    got464 = c.recv_until("464", 2.0)
    got001 = "001" in c.buf
    results.append(("wrong_password_rejected", got464 and not got001, CRIT,
                    "464 sent, 001 withheld" if (got464 and not got001)
                    else "buf=%r" % c.buf[:200]))
    c.close()

    # commands must not run before registration
    c = IRCClient(HOST, server.port)
    c.send("JOIN #early\r\n")
    got451 = c.recv_until("451", 2.0)
    results.append(("blocks_before_register", got451, CRIT,
                    "451 ERR_NOTREGISTERED" if got451 else "command allowed pre-registration"))
    c.close()

    # duplicate nick -> 433
    n = uniq_nick("dup")
    a = IRCClient(HOST, server.port); a.register(n, pw)
    b = IRCClient(HOST, server.port)
    b.send("PASS %s\r\n" % pw); b.send("NICK %s\r\n" % n); b.send("USER y 0 * :y\r\n")
    got433 = b.recv_until("433", 2.0)
    results.append(("duplicate_nick_rejected", got433, CRIT,
                    "433 ERR_NICKNAMEINUSE" if got433 else "duplicate nick accepted"))
    a.close(); b.close()


def t_fragmentation(server, results):
    pw = server.password
    # byte-by-byte delivery
    c = IRCClient(HOST, server.port)
    payload = ("PASS %s\r\nNICK %s\r\nUSER f 0 * :f\r\n" % (pw, uniq_nick("byt"))).encode()
    for ch in payload:
        c.send(bytes([ch]))
        time.sleep(0.001)
    ok = c.recv_until("001", 4.0)
    results.append(("partial_byte_by_byte", ok, CRIT,
                    "registers when data arrives 1 byte at a time" if ok else "failed on byte-by-byte input"))
    c.close()

    # \r\n split across two packets
    c = IRCClient(HOST, server.port)
    n = uniq_nick("spl")
    c.send("PASS %s\r\nNICK %s\r" % (pw, n))
    time.sleep(0.2)
    c.send("\nUSER g 0 * :g\r\n")
    ok = c.recv_until("001", 4.0)
    results.append(("partial_crlf_split", ok, CRIT,
                    "handles a line boundary split across packets" if ok else "failed on split \\r\\n"))
    c.close()

    # several commands in a single send
    c = IRCClient(HOST, server.port)
    n = uniq_nick("bat")
    c.send("PASS %s\r\nNICK %s\r\nUSER h 0 * :h\r\nJOIN #bat\r\n" % (pw, n))
    ok = c.recv_until("001", 4.0) and c.recv_until("JOIN", 2.0)
    results.append(("batched_commands", ok, CRIT,
                    "processes multiple commands from one packet" if ok else "batched commands not all processed"))
    c.close()


def _join(client, chan, key=""):
    client.send("JOIN %s%s\r\n" % (chan, (" " + key) if key else ""))

def t_privmsg(server, results):
    pw = server.password
    a = IRCClient(HOST, server.port); a.register(uniq_nick("pa"), pw)
    b = IRCClient(HOST, server.port); nb = uniq_nick("pb"); b.register(nb, pw)
    c = IRCClient(HOST, server.port); c.register(uniq_nick("pc"), pw)
    for cl in (a, b, c):
        _join(cl, "#msg"); cl.drain(0.3)
    a.drain(0.3); b.drain(0.3); c.drain(0.3)
    a.buf = b.buf = c.buf = ""
    a.send("PRIVMSG #msg :hello_channel\r\n")
    got_b = b.recv_until("hello_channel", 2.0)
    got_c = c.recv_until("hello_channel", 2.0)
    no_echo = "hello_channel" not in a.buf
    results.append(("privmsg_channel_relay", got_b and got_c and no_echo, CRIT,
                    "delivered to other members, not echoed to sender"
                    if (got_b and got_c and no_echo)
                    else "b=%s c=%s echo=%s" % (got_b, got_c, not no_echo)))

    # direct message to a nick
    a.buf = ""
    a.send("PRIVMSG %s :direct_hi\r\n" % nb)
    got = b.recv_until("direct_hi", 2.0)
    results.append(("privmsg_direct", got, CRIT,
                    "PRIVMSG <nick> reaches the target" if got else "direct message not delivered"))

    # unknown nick -> 401
    a.buf = ""
    a.send("PRIVMSG ghost0 :x\r\n")
    got401 = a.recv_until("401", 2.0)
    results.append(("privmsg_no_such_nick", got401, WARN,
                    "401 ERR_NOSUCHNICK" if got401 else "no 401 for unknown target"))
    for cl in (a, b, c): cl.close()


def t_modes(server, results):
    pw = server.password
    # +k : channel key
    op = IRCClient(HOST, server.port); op.register(uniq_nick("ok"), pw)
    _join(op, "#key"); op.drain(0.3)
    op.send("MODE #key +k s3cret\r\n"); op.drain(0.3)
    out = IRCClient(HOST, server.port); out.register(uniq_nick("uk"), pw)
    _join(out, "#key"); rej = out.recv_until("475", 2.0)
    _join(out, "#key", "s3cret"); acc = out.recv_until("JOIN", 2.0)
    results.append(("mode_k_key", rej and acc, CRIT,
                    "join blocked without key (475), allowed with key" if (rej and acc)
                    else "reject=%s accept=%s" % (rej, acc)))
    op.close(); out.close()

    # +i : invite only
    op = IRCClient(HOST, server.port); op.register(uniq_nick("oi"), pw)
    _join(op, "#inv"); op.drain(0.3)
    op.send("MODE #inv +i\r\n"); op.drain(0.3)
    out = IRCClient(HOST, server.port); no = uniq_nick("ui"); out.register(no, pw)
    _join(out, "#inv"); rej = out.recv_until("473", 2.0)
    op.send("INVITE %s #inv\r\n" % no); op.drain(0.3)
    _join(out, "#inv"); acc = out.recv_until("JOIN", 2.0)
    results.append(("mode_i_invite_only", rej and acc, CRIT,
                    "join blocked (473), allowed after INVITE" if (rej and acc)
                    else "reject=%s accept_after_invite=%s" % (rej, acc)))
    op.close(); out.close()

    # +l : user limit
    op = IRCClient(HOST, server.port); op.register(uniq_nick("ol"), pw)
    _join(op, "#lim"); op.drain(0.3)
    op.send("MODE #lim +l 1\r\n"); op.drain(0.3)   # already 1 member -> full
    out = IRCClient(HOST, server.port); out.register(uniq_nick("ul"), pw)
    _join(out, "#lim"); full = out.recv_until("471", 2.0)
    results.append(("mode_l_limit", full, CRIT,
                    "471 ERR_CHANNELISFULL enforced" if full else "user limit not enforced"))
    op.close(); out.close()

    # +t : topic restricted to operators
    op = IRCClient(HOST, server.port); n_ot = uniq_nick("ot"); op.register(n_ot, pw)
    _join(op, "#top"); op.drain(0.3)
    op.send("MODE #top +t\r\n"); op.drain(0.3)
    reg = IRCClient(HOST, server.port); nr = uniq_nick("ur"); reg.register(nr, pw)
    _join(reg, "#top"); reg.drain(0.3); reg.buf = ""
    reg.send("TOPIC #top :hacked\r\n")
    denied = reg.recv_until("482", 2.0)
    results.append(("mode_t_topic_lock", denied, CRIT,
                    "482 CHANOPRIVSNEEDED for non-op TOPIC" if denied else "non-op could set topic under +t"))

    # +o : grant operator; the newly-opped member can now use an op command
    op.send("MODE #top +o %s\r\n" % nr); op.drain(0.3); reg.drain(0.3)
    op.buf = ""
    reg.send("KICK #top %s :bye\r\n" % n_ot)   # reg kicks the original op
    opped = op.recv_until("KICK", 2.0)
    results.append(("mode_o_grant_op", opped, CRIT,
                    "member granted +o can KICK" if opped else "+o grant did not confer operator powers"))
    reg.close(); op.close()


def t_kick_invite_topic(server, results):
    pw = server.password
    op = IRCClient(HOST, server.port); no = uniq_nick("ko"); op.register(no, pw)
    victim = IRCClient(HOST, server.port); nv = uniq_nick("kv"); victim.register(nv, pw)
    _join(op, "#ops"); op.drain(0.3)
    _join(victim, "#ops"); victim.drain(0.3); op.drain(0.3)
    op.buf = victim.buf = ""
    # TOPIC set + broadcast
    op.send("TOPIC #ops :welcome\r\n")
    topic_seen = victim.recv_until("welcome", 2.0)
    results.append(("topic_broadcast", topic_seen, CRIT,
                    "TOPIC change broadcast to members" if topic_seen else "topic not broadcast"))
    # KICK
    op.buf = victim.buf = ""
    op.send("KICK #ops %s :out\r\n" % nv)
    kicked = victim.recv_until("KICK", 2.0)
    results.append(("kick", kicked, CRIT,
                    "victim receives KICK" if kicked else "no KICK message delivered"))
    # non-member kick attempt already covered by perms; just ensure server fine
    op.close(); victim.close()


def t_nick_in_channel_hang(server, results):
    """The classic trap: change NICK while joined to a non-empty channel."""
    pw = server.password
    a = IRCClient(HOST, server.port)
    if not a.register(uniq_nick("hg"), pw):
        results.append(("nick_change_in_channel", False, CRIT, "setup failed: could not register"))
        return
    _join(a, "#hang")
    a.recv_until("JOIN", 2.0)
    a.send("NICK hg_x\r\n")            # <-- triggers the buggy loop if present
    time.sleep(0.4)
    ok, detail = check_alive(server, timeout=5.0)
    a.close()
    results.append(("nick_change_in_channel", ok, CRIT,
                    "no hang after NICK-in-channel" if ok
                    else "SERVER WEDGED after NICK while in a channel -> " + detail))


def t_flood(server, results):
    pw = server.password
    senders = []
    a = IRCClient(HOST, server.port); a.register(uniq_nick("fa"), pw); _join(a, "#flood")
    b = IRCClient(HOST, server.port); b.register(uniq_nick("fb"), pw); _join(b, "#flood")
    a.drain(0.3); b.drain(0.3)
    N = 5000
    try:
        blob = ("PRIVMSG #flood :msg\r\n").encode()
        for _ in range(N):
            a.send(blob)
            # opportunistically drain b so its recv buffer doesn't back-pressure us
            try:
                b.sock.setblocking(False)
                b.sock.recv(65536)
            except (BlockingIOError, OSError):
                pass
            finally:
                b.sock.setblocking(True); b.sock.settimeout(0.3)
    except OSError as e:
        results.append(("flood_send", False, CRIT, "send failed mid-flood: %s" % e))
    a.close(); b.close()
    ok, detail = check_alive(server)
    results.append(("flood_survives", ok, CRIT,
                    "server alive & responsive after %d msg flood" % N if ok
                    else "server died/hung under flood -> " + detail))


def t_concurrency(server, results):
    pw = server.password
    N = 120
    ok_count = [0]
    lock = threading.Lock()
    clients = []
    clients_lock = threading.Lock()

    def worker(i):
        try:
            c = IRCClient(HOST, server.port, connect_timeout=8.0)
        except OSError:
            return
        with clients_lock:
            clients.append(c)
        if c.register(uniq_nick("c"), pw, timeout=8.0):
            _join(c, "#big")
            c.send("PRIVMSG #big :hi\r\n")
            with lock:
                ok_count[0] += 1

    threads = [threading.Thread(target=worker, args=(i,)) for i in range(N)]
    for t in threads: t.start()
    for t in threads: t.join(timeout=20)
    for c in clients: c.close()
    ok, detail = check_alive(server)
    passed = ok and ok_count[0] >= int(N * 0.95)
    results.append(("concurrency_%d_clients" % N, passed, CRIT,
                    "%d/%d registered+joined, server responsive" % (ok_count[0], N) if passed
                    else "%d/%d registered; alive=%s (%s)" % (ok_count[0], N, ok, detail)))


def t_fd_leak(server, results):
    pw = server.password
    if server.fd_count() < 0:
        results.append(("fd_leak", True, WARN, "cannot read /proc fd table; skipped"))
        return
    # let things settle, take a baseline
    time.sleep(0.5)
    base = server.fd_count()
    CYCLES = 400
    for i in range(CYCLES):
        try:
            c = IRCClient(HOST, server.port, connect_timeout=3.0)
            c.register(uniq_nick("d"), pw, timeout=3.0)
            c.close()
        except OSError:
            pass
    # give the server time to reap closed sockets (poll timeout is 100ms)
    time.sleep(2.0)
    after = server.fd_count()
    leaked = after - base
    passed = server.alive() and leaked <= 8
    results.append(("fd_leak", passed, CRIT,
                    "fd count stable across %d connect/disconnect cycles (base=%d after=%d)"
                    % (CYCLES, base, after) if passed
                    else "possible fd leak: base=%d after=%d delta=%d over %d cycles"
                    % (base, after, leaked, CYCLES)))


def t_malformed(server, results):
    pw = server.password
    # a barrage of junk on one connection
    c = IRCClient(HOST, server.port)
    junk = [
        b"\r\n\r\n\r\n",
        b"     \r\n",
        b":\r\n",
        b"PRIVMSG\r\n",
        b"JOIN\r\n",
        b"MODE\r\n",
        b"NICK\r\n",
        b"KICK #x\r\n",
        b"\x00\x01\x02\xff\xfe garbage \x00\r\n",
        b"FOOBARCMD with random args\r\n",
        (b"A" * 100000) + b"\r\n",             # oversized line
        b"PASS " + (b"x" * 5000) + b"\r\n",
    ]
    try:
        for j in junk:
            c.send(j)
            time.sleep(0.02)
    except OSError:
        pass
    c.close()
    # oversized line with NO newline (unbounded-buffer probe), then drop
    try:
        c2 = IRCClient(HOST, server.port)
        c2.send(b"B" * 300000)
        c2.close()
    except OSError:
        pass
    # abrupt RST mid-command
    try:
        c3 = IRCClient(HOST, server.port)
        c3.sock.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER,
                           __import__("struct").pack("ii", 1, 0))
        c3.send("PASS %s\r\nNI" % pw)
        c3.close()   # sends RST
    except OSError:
        pass
    ok, detail = check_alive(server)
    results.append(("malformed_input_survives", ok, CRIT,
                    "server survives junk / oversized / RST input" if ok
                    else "server died/hung on malformed input -> " + detail))


def t_slow_reader(server, results):
    """A member that never reads; others flood the channel. Server must not
    hang or crash even though this client's send buffer fills up."""
    pw = server.password
    slow = IRCClient(HOST, server.port); slow.register(uniq_nick("sl"), pw); _join(slow, "#slow")
    slow.drain(0.3)
    fast = IRCClient(HOST, server.port); fast.register(uniq_nick("sf"), pw); _join(fast, "#slow")
    fast.drain(0.3)
    big = "PRIVMSG #slow :" + ("Z" * 400) + "\r\n"
    try:
        for _ in range(4000):
            fast.send(big)          # slow never recv()s -> its kernel buffer fills
    except OSError:
        pass
    ok, detail = check_alive(server)
    results.append(("slow_reader_survives", ok, CRIT,
                    "server stays responsive with a stalled reader" if ok
                    else "server blocked/died on a slow reader -> " + detail))
    slow.close(); fast.close()


def t_protocol_format(server, results):
    """Non-fatal conformance checks against what a real IRC client expects.
    These are WARN level: they don't crash the server but can make the
    reference client mis-parse messages."""
    pw = server.password
    a = IRCClient(HOST, server.port); a.register(uniq_nick("qa"), pw)
    b = IRCClient(HOST, server.port); b.register(uniq_nick("qb"), pw)
    _join(a, "#fmt"); a.drain(0.3)
    b.buf = ""
    _join(b, "#fmt")                 # a should see b's JOIN broadcast
    a.recv_until("JOIN", 2.0)
    join_line = ""
    for line in a.buf.splitlines():
        if "JOIN" in line:
            join_line = line
            break
    # RFC form is ":nick!user@host JOIN #chan" (or "JOIN :#chan").
    bad_join = "JOIN:" in join_line or "JOIN: " in join_line
    results.append(("proto_join_format", not bad_join, WARN,
                    "JOIN broadcast looks RFC-shaped: %r" % join_line if not bad_join
                    else "JOIN broadcast is malformed for real clients: %r" % join_line))

    # MODE query reply should start with ':' (source prefix)
    a.buf = ""
    a.send("MODE #fmt\r\n")
    a.recv_until("324", 2.0)
    mode_line = ""
    for line in a.buf.splitlines():
        if "324" in line:
            mode_line = line
            break
    bad_mode = bool(mode_line) and not mode_line.startswith(":")
    results.append(("proto_mode_reply_prefix", not bad_mode, WARN,
                    "MODE 324 reply prefixed correctly" if not bad_mode
                    else "MODE 324 reply missing leading ':' -> %r" % mode_line))
    a.close(); b.close()


# ---------------------------------------------------------------------------
# runner
# ---------------------------------------------------------------------------

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--binary", default=None, help="path to ircserv (default: ./ircserv next to this script)")
    ap.add_argument("--password", default="testpass")
    ap.add_argument("--no-build", action="store_true", help="skip 'make re'")
    args = ap.parse_args()

    here = os.path.dirname(os.path.abspath(__file__))
    binary = args.binary or os.path.join(here, "ircserv")
    logpath = os.path.join(here, "stress_server.log")

    results = []

    print("=" * 70)
    print(" ft_irc heavy stress test")
    print("=" * 70)

    if not args.no_build:
        print("[*] building (make re) ...")
        t_build(here, results)
        if not results[-1][1]:
            report(results)
            return 1

    if not os.path.exists(binary):
        print("!! binary not found: %s" % binary)
        return 1

    server = ServerProc(binary, args.password, logpath)
    if not server.start():
        print("!! server failed to start (see %s)" % logpath)
        return 1
    print("[*] server up on port %d (pid %d), log: %s"
          % (server.port, server.proc.pid, logpath))

    groups = [
        ("registration",       t_registration),
        ("fragmentation",      t_fragmentation),
        ("privmsg",            t_privmsg),
        ("channel modes",      t_modes),
        ("kick/invite/topic",  t_kick_invite_topic),
        ("protocol format",    t_protocol_format),
        ("NICK-in-channel hang", t_nick_in_channel_hang),
        ("flood",              t_flood),
        ("concurrency",        t_concurrency),
        ("fd leak",            t_fd_leak),
        ("malformed input",    t_malformed),
        ("slow reader",        t_slow_reader),
    ]

    try:
        for label, fn in groups:
            print("[*] %s ..." % label)
            before = len(results)
            try:
                fn(server, results)
            except Exception as e:
                results.append((label, False, CRIT, "test harness exception: %r" % e))
            # recover the server if a test wedged/killed it, so the rest still run
            if not ensure_healthy(results, server, label):
                print("    -> server was restarted (it went down during '%s')" % label)
    finally:
        server.stop()

    return report(results)


def report(results):
    print("\n" + "=" * 70)
    print(" RESULTS")
    print("=" * 70)
    crit_fail = warn_fail = passed = 0
    for name, ok, sev, detail in results:
        tag = "PASS" if ok else ("FAIL" if sev == CRIT else "WARN")
        mark = "OK " if ok else ("XX " if sev == CRIT else "!! ")
        print("  [%s] %-28s %s" % (mark.strip().ljust(2), name, "" if ok else "- " + detail))
        if ok:
            passed += 1
        elif sev == CRIT:
            crit_fail += 1
        else:
            warn_fail += 1

    print("-" * 70)
    print("  passed: %d   critical failures: %d   warnings: %d"
          % (passed, crit_fail, warn_fail))
    print("=" * 70)
    if crit_fail == 0 and warn_fail == 0:
        print("  VERDICT: READY  — no critical failures, no warnings.")
    elif crit_fail == 0:
        print("  VERDICT: LIKELY READY  — no crashes/hangs, but %d conformance warning(s)" % warn_fail)
        print("           to fix before defense (real clients may mis-parse).")
    else:
        print("  VERDICT: NOT READY  — %d CRITICAL failure(s). An evaluator will" % crit_fail)
        print("           reproduce these. Fix before submitting.")
    print("=" * 70)
    return 1 if crit_fail else 0


if __name__ == "__main__":
    sys.exit(main())
