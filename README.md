# ft_irc — IRC Server in C++98

An IRC server built from scratch in C++98 as part of the 42 curriculum.
Connect any standard IRC client (WeeChat, HexChat, LimeChat) to your server and chat in real time.

---

## Usage

```bash
make
./ircserv <port> <password>
```

Example:
```bash
./ircserv 6667 secret
```

---

## What it does

This server handles multiple clients simultaneously using a single poll() call and non-blocking sockets. No threads, no forking — just one loop watching all connections at once.

Clients must authenticate with PASS, then set a nickname with NICK and a username with USER before they can do anything else. Once registered they can join channels, send messages, and use operator commands.

---

## Commands

**Registration**
- PASS — authenticate with the server password
- NICK — set or change your nickname
- USER — set your username and realname

**Messaging**
- PRIVMSG — send a message to a user or channel
- NOTICE — same as PRIVMSG but no automatic replies

**Channels**
- JOIN — join or create a channel
- PART — leave a channel
- QUIT — disconnect from the server
- NAMES — list users in a channel
- WHO — get info about channel members

**Operator only**
- KICK — eject a user from the channel
- INVITE — invite a user to the channel
- TOPIC — view or change the channel topic
- MODE — change channel settings:
  - +i : invite-only channel
  - +t : only operators can change the topic
  - +k : set or remove a channel password
  - +o : give or take operator privileges
  - +l : set or remove a user limit

---

## Quick test with netcat

```bash
nc 127.0.0.1 6667
PASS secret
NICK alice
USER alice 0 * :Alice
JOIN #general
PRIVMSG #general :hello world
```

## Quick test with WeeChat

```
/server add local 127.0.0.1/6667 -password=secret -notls
/connect local
/join #general
```

---

## Project structure

```
ft_irc/
├── Makefile
├── main.cpp
├── include/
│   ├── Server.hpp
│   ├── Client.hpp
│   ├── Channel.hpp
│   ├── Parser.hpp
│   ├── Commands.hpp
│   ├── Helpers.hpp
│   └── Replies.hpp
├── src/
│   ├── Server.cpp
│   ├── Helpers.cpp
│   ├── Client.cpp
│   ├── Channel.cpp
│   └── Parser.cpp
└── commands/
    ├── Pass.cpp   Nick.cpp   User.cpp
    ├── Join.cpp   Part.cpp   Privmsg.cpp
    ├── Kick.cpp   Invite.cpp Topic.cpp
    └── Mode.cpp
```

---

## Signals

- CTRL+C — clean shutdown
- CTRL+Z — process suspends and resumes cleanly
- SIGPIPE — ignored so the server never crashes on a dead client