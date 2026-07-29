# ft_irc — Heavy Stress Test

`stress_test.py` is a self-contained (stdlib-only) harness that builds the
server, launches it on a free port, and hammers it the way a 42 evaluator or a
real IRC client will during defense.

## Run it

```bash
python3 stress_test.py                 # builds with `make re`, then tests
python3 stress_test.py --no-build      # test the existing ./ircserv
python3 stress_test.py --password foo  # choose the server password
```

Exit code is `0` only when there are **no critical failures**. Full server
output (including the `[fd=..]` logs) is captured to `stress_server.log`.

Because the server is single-threaded, a hang or crash in any handler takes the
whole process down. After every test group the harness runs a **liveness probe**
(a fresh client must connect and register within a few seconds). If the server
is dead or wedged it is flagged and **restarted**, so the remaining tests still
run and you get a complete picture in one pass.

## What it checks

| Area | Tests |
|------|-------|
| Build | clean compile under `-Wall -Wextra -Werror -std=c++98` |
| Registration | PASS/NICK/USER → 001, wrong password → 464, commands blocked pre-registration (451), duplicate nick → 433 |
| Packet fragmentation | byte-by-byte delivery, `\r\n` split across packets, several commands batched in one send |
| Messaging | PRIVMSG channel relay (no self-echo), PRIVMSG to nick, 401 for unknown target |
| Channel modes | `+k` key, `+i` invite-only, `+l` limit, `+t` topic lock, `+o` grant operator |
| Operator commands | KICK, INVITE, TOPIC broadcast |
| **NICK-in-channel** | change NICK while joined to a non-empty channel (classic hang trap) |
| Load | 5000-message flood, 120 concurrent clients |
| Resource leaks | 400 connect/disconnect cycles, `/proc/<pid>/fd` before/after |
| Robustness | NUL bytes, oversized lines, unbounded no-newline input, abrupt RST |
| Slow reader | a member that never drains its socket while others flood |
| Conformance (WARN) | JOIN broadcast shape, MODE 324 reply prefix |

Severity is either **CRITICAL** (crash / hang / leak / core feature broken —
an evaluator will reproduce it) or **WARN** (won't crash the server but a real
client may mis-parse it).

## Latest result (branch snapshot)

```
passed: 23   critical failures: 1   warnings: 2
```

- **CRITICAL — `nick_change_in_channel`**: the server *wedges* (infinite loop)
  when a registered client sends `NICK` while joined to a channel.
  Root cause: `commands/Nick.cpp` inner loop increments the outer index `i`
  instead of the iterator `it`, so `it != clients.end()` never becomes false.
- **WARN — `proto_join_format`**: JOIN is broadcast as
  `:nick!user@localhost JOIN: #chan`. The `JOIN:` token is not valid IRC; a real
  client (irssi / the reference client) will not register the join. Same issue
  affects the NICK-change broadcast (`NICK:`). RFC form is `... JOIN #chan`.
- **WARN — `proto_mode_reply_prefix`**: the `MODE` query reply (`324`) is sent as
  `ircserv 324 ...` with no leading `:` source prefix.

Everything else — auth, all channel modes, kick/invite/topic, message relay,
fragmented input, 120 concurrent clients, fd stability, flood, malformed input,
and a stalled reader — passed.
