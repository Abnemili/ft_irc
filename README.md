*This project has been created as part of the 42 curriculum by [abnemili], [mel-ouaj].*

# ft_irc — IRC Server

## Description

ft_irc is a fully functional IRC (Internet Relay Chat) server written in C++98. The goal is to implement a real TCP/IP server that behaves like an actual IRC server — multiple clients can connect simultaneously, authenticate, join channels, send messages, and interact using standard IRC commands.

The server is built around a single `poll()` call that watches all connected file descriptors at once, allowing the server to handle many clients without threads or forking. It is fully compatible with standard IRC clients such as HexChat and WeeChat.

Key features:
- Multi-client support with no blocking
- Full client registration flow (PASS, NICK, USER)
- Public channel messaging with broadcast to all members
- Private messaging between users
- Channel operator system with KICK, INVITE, TOPIC, and MODE commands
- MODE flags: invite-only (+i), topic restriction (+t), channel password (+k), operator (+o), user limit (+l)
- Clean shutdown on SIGINT and SIGTERM

---

## Instructions

**Compilation**
```bash
make
```

**Run the server**
```bash
./ircserv <port> <password>
```

Example:
```bash
./ircserv 6667 secret
```

**Connect with netcat (raw testing)**
```bash
nc -C 127.0.0.1 6667
PASS secret
NICK alice
USER alice 0 * :Alice
JOIN #general
PRIVMSG #general :hello
```

**Connect with HexChat**
```
Add network → Server: 127.0.0.1/6667 → Password: secret
/join #general
```

**Cleanup**
```bash
make clean   # remove object files
make fclean  # remove object files and binary
make re      # full recompile
```

---

## Resources

**RFC & Protocol**
- [RFC 1459 — Internet Relay Chat Protocol](https://datatracker.ietf.org/doc/html/rfc1459) — the original IRC specification
- [Modern IRC Client Protocol](https://modern.ircdocs.horse/) — cleaner and more up to date reference
- [Chirc — IRC project from University of Chicago](http://chi.cs.uchicago.edu/chirc/index.html) — excellent guided breakdown of IRC server implementation

**Networking**
- [Beej's Guide to Network Programming](https://beej.us/guide/bgnet/) — the definitive guide to sockets in C/C++, covers poll(), recv(), send(), bind(), and more
- [Linux man pages — poll(2)](https://man7.org/linux/man-pages/man2/poll.2.html)
- [Linux man pages — socket(2)](https://man7.org/linux/man-pages/man2/socket.2.html)

**How AI was used**

Claude (Anthropic) was used throughout this project for the following tasks:
- Generating the initial project file structure and roadmap
- Explaining low-level networking concepts (poll multiplexing, TCP stream buffering, non-blocking I/O)

AI was used as a learning and productivity tool. All code was reviewed, understood, and validated by the team before being committed.

