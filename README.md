# ft_irc

An IRC server written from scratch in C++98, no external libraries. It speaks enough of
RFC 1459/2812 that a real client (irssi, HexChat) can connect, register, join channels and
talk to people, and it survives being poked with `nc`.

This is the 42/1337 `ft_irc` project, done by two of us. See [Who did what](#who-did-what)
at the bottom.

## Build

```bash
make          # builds ./ircserv
make re       # rebuild from scratch
make fclean   # remove objects + binary
```

Compiled with `c++ -Wall -Wextra -Werror -std=c++98`. Nothing else is needed, there are no
dependencies to install.

## Run

```bash
./ircserv <port> <password>
./ircserv 6667 hunter2
```

Both arguments are mandatory. The port has to be a plain number in `1..65535`, anything
else exits with an error instead of doing something weird later. The password is what
clients must send with `PASS` before they're allowed to register.

`Ctrl-C` (SIGINT) or SIGTERM stops the loop and frees everything on the way out.

## Connecting

With a real client:

```bash
irssi -c 127.0.0.1 -p 6667 -w hunter2
```

Or by hand, which is honestly how we spent most of our debugging time:

```bash
nc -C 127.0.0.1 6667
PASS hunter2
NICK bob
USER bob 0 * :Bob The Tester
JOIN #general
PRIVMSG #general :hello?
```

`nc -C` sends proper `\r\n`. If your netcat doesn't have `-C`, don't worry, the server
accepts bare `\n` too.

Order of the handshake: `PASS` first, then `NICK` and `USER` in whichever order. Until
you're registered, anything else gets a `451 You have not registered`.

## Commands

| Command | Notes |
| --- | --- |
| `PASS <password>` | Must match the server password, must come before registration |
| `NICK <nick>` | Unique, 9 characters max. Can be changed later, channels get told |
| `USER <user> 0 * :<realname>` | Completes registration |
| `JOIN #chan[,#chan2] [key[,key2]]` | Multiple channels and keys in one line work |
| `PART #chan` | Leave. Empty channels are deleted |
| `PRIVMSG <target> :<text>` | Target is a nick or a channel |
| `NOTICE <target> :<text>` | Same path as PRIVMSG |
| `TOPIC #chan [:<topic>]` | No topic argument = read it. Setting it needs op if `+t` |
| `KICK #chan <nick> [:<reason>]` | Operator only |
| `INVITE <nick> #chan` | Operator only, whitelists the nick for `+i` channels |
| `MODE #chan [flags] [args]` | See below. No flags = query current modes |
| `NAMES #chan`, `WHO #chan` | Member lists, enough for clients to fill their sidebar |
| `PING <token>` / `PONG` | We answer PING, we ignore PONG |
| `QUIT` | Closes the connection and tells the channels |

Whoever creates a channel becomes its operator.

## Channel modes

| Mode        |    Effect   |
|     ---     |      ---    |
| `+i`        / `-i`        | Invite-only |
| `+t`        / `-t`        | Only operators can change the topic |
| `+k <key>`  / `-k`        | Channel password |
| `+l <n>`    / `-l`        | User limit |
| `+o <nick>` / `-o <nick>` | Give or take operator status |

Flags can be combined, arguments are consumed in order:

```
MODE #general +itk 42secret
MODE #general +o alice
MODE #general -l
```

## How it's put together

```
main.cpp              argument checks, then Server::run()
include/              headers
src/Server.cpp        socket setup, the poll loop, client bookkeeping, dispatch
src/Client.cpp        one connected user: fd, nick, user, state, recv buffer
src/Channel.cpp       members, operators, invite list, topic, modes
src/Parser.cpp        raw line -> prefix / command / params
src/Helpers.cpp       channel and nick lookups, broadcast, NAMES
commands/*.cpp        one file per command, all with the same signature
```

A few things worth knowing about the design:

- **One `poll()` for everything.** The listening socket and every client socket live in the
  same `pollfd` vector, all of them non-blocking. No threads, no `fork`, and nothing in the
  loop can block on a single slow client.
- **Every client has its own receive buffer.** We append whatever `recv` gives us, then peel
  off complete lines. A command split across two packets just waits in the buffer until the
  rest shows up, which is exactly the `nc` case the subject warns about:

  ```bash
  printf 'PRIV' | nc -C 127.0.0.1 6667 &   # then send 'MSG #general :hi\r\n' later
  ```
- **Channels only hold pointers.** Clients are owned by the server, and when the last member
  leaves a channel, the channel object is destroyed.

## Things we know aren't perfect

Being honest here rather than pretending:

- Outgoing data goes straight to `send()` instead of being queued and flushed on `POLLOUT`.
  It's fine in practice, but a client that never drains its socket could make a write stall.
- The host part of prefixes is hardcoded to `localhost`, we don't resolve the peer address.
- No ping timeout, so a connection that dies without closing sticks around until the socket
  actually errors out.
- `WHO` and `NAMES` are the minimum that keeps clients happy, not the full RFC replies.

## Who did what

Roughly split, though we reviewed each other's code and rewrote plenty of it together:

- **Abdelmoula Nemili** ([@Abnemili](https://github.com/Abnemili), `abnemili`) — sockets,
  poll loop, parser, `Server`/`Client`/`Channel`, registration.
- **Mohamed Amine El Ouajid** (`mel-ouaj`) — the command layer in `commands/`, modes and
  operator rules.
