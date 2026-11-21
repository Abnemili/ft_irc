*This project has been created as part of the 42 curriculum by [abnemili], [mel-ouaj].*

# ft_irc — IRC Server in C++98

**A working IRC server, built from raw TCP sockets.** Many users connect at the same time with a real IRC client (HexChat, WeeChat, netcat), register, join channels, chat, and moderate them with operator commands. There are no threads and no `fork()`: one `poll()` loop serves every client.

![C++98](https://img.shields.io/badge/C++98-00599c?logo=cplusplus&logoColor=white)
![Sockets](https://img.shields.io/badge/TCP%2FIP-sockets-555)
![poll](https://img.shields.io/badge/I%2FO-poll()-555)
![Team](https://img.shields.io/badge/team-2_people-8a6935)

## Description

ft_irc is an IRC (Internet Relay Chat) server written in C++98. It implements the server side of the IRC protocol on top of plain TCP sockets, so standard IRC clients can connect to it and use it like a real server.

### How it works

```text
poll() waits on the listening socket + every client socket
  │
  ├─ listening socket ready ─► accept() ─► new Client (non-blocking fd)
  │
  └─ client socket ready ───► recv() ─► append to that client's buffer
                                          │
                                          ▼
                              take each complete line ("\n")
                                          │
                                          ▼
                              Parser ─► command handler (JOIN, MODE, KICK, …)
                                          │
                                          ▼
                              update Client / Channel state
                                          │
                                          ▼
                              send replies / broadcast to channel members
```

- **One event loop.** A single `poll()` call watches the listening socket and every client socket. All sockets are non-blocking (`fcntl(O_NONBLOCK)`), so a slow client can never freeze the others.
- **TCP is a stream, not messages.** Data may arrive in pieces or several commands at once. Each client keeps its own buffer, and the server only processes complete lines. This is the difference between "works with netcat" and "works under real traffic".
- **Clean structure.** `Server` (sockets and the event loop), `Client` (connection state and buffer), `Channel` (members, operators, modes), `Parser` (splits a line into command and parameters), and one file per command under `commands/`.
- **Safe shutdown.** `SIGINT`/`SIGTERM` close every socket cleanly. `SIGPIPE` is ignored, so a client disconnecting mid-send can't kill the server.

### Features

| Area | Supported |
| --- | --- |
| Registration | `PASS` → `NICK` → `USER`, with numeric replies and error codes |
| Messaging | Channel messages broadcast to all members, private messages between users |
| Channels | `JOIN`, `PART`, `TOPIC` |
| Operators | `KICK`, `INVITE`, `MODE` |
| Channel modes | `+i` invite-only · `+t` topic locked to operators · `+k` password · `+o` give/take operator · `+l` user limit |
| Connection | `PING`/`PONG` keep-alive, `QUIT` with a notice to the user's channels |

## Instructions

**Build**
```bash
make            # builds ./ircserv
```

**Run**
```bash
./ircserv <port> <password>
./ircserv 6667 secret
```

**Try it with netcat** (`-C` sends the `\r\n` line endings IRC expects)
```bash
nc -C 127.0.0.1 6667
PASS secret
NICK alice
USER alice 0 * :Alice
JOIN #general
PRIVMSG #general :hello
```

**Try it with HexChat**
```
Add network → Server: 127.0.0.1/6667 → Password: secret
/join #general
```

Open two clients and join the same channel to see messages, `KICK`, `TOPIC` and `MODE` in action.

**Clean up**
```bash
make clean      # remove object files
make fclean     # remove object files and the binary
make re         # full rebuild
```

## What I learned

- How a server handles many connections at once without threads, using I/O multiplexing with `poll()`
- Why TCP needs application-level framing, and how to buffer partial messages correctly
- Reading a protocol spec (RFC 1459) and turning it into code: numeric replies, error cases, permissions
- Splitting a C++98 codebase so two people can work on it at once: one file per command, with shared server and channel state

## Resources

**RFC & Protocol**
- [RFC 1459 — Internet Relay Chat Protocol](https://datatracker.ietf.org/doc/html/rfc1459): the original IRC specification
- [Modern IRC Client Protocol](https://modern.ircdocs.horse/): a cleaner, up-to-date reference
- [Chirc — IRC project from the University of Chicago](http://chi.cs.uchicago.edu/chirc/index.html): a guided breakdown of an IRC server implementation

**Networking**
- [Beej's Guide to Network Programming](https://beej.us/guide/bgnet/): sockets, `poll()`, `recv()`, `send()`, `bind()`
- [poll(2)](https://man7.org/linux/man-pages/man2/poll.2.html) and [socket(2)](https://man7.org/linux/man-pages/man2/socket.2.html) man pages

**How AI was used**

Claude (Anthropic) was used during this project to:
- Generate the initial project file structure and roadmap
- Explain low-level networking concepts (poll multiplexing, TCP stream buffering, non-blocking I/O)

AI was used as a learning and productivity tool. The team reviewed, understood and tested all code before committing it.
