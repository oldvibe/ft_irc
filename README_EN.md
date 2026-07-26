# ft_irc Project Architecture & Task Distribution Plan (42/1337)

This document outlines the parallel work strategy for a 3-person team on the `ft_irc` project (C++98).

## Global Objective

Build a non-blocking IRC server handling multiple clients through I/O multiplexing (typically `poll()`), without using multithreading, while strictly following C++98 standards and RFC 1459/2812.

## Current Integrated Flow

```text
NetworkServer -> IrcProtocol -> IrcBufferManager -> IrcParser
              -> IrcCommandDispatcher -> CommandExecutor -> command handler
              -> ClientOutput -> NetworkServer output queue
```

- [Parser step-by-step guide](docs/PARSER_GUIDE_STEP_BY_STEP.md)
- [Network-engine compatibility guide](docs/NETWORK_ENGINE_COMPATIBILITY.md)
- [Complete Mermaid architecture flowchart](docs/FT_IRC_COMPLETE_FLOWCHART.mmd)
- [Parser integration contract](PARSER_INTEGRATION.md)

## Build and Verify

```sh
make
make test
./ircserv <port> <password>
```

## Task Distribution (3 People in Parallel)

### 👤 Person 1: Network Engine & Core Server

Responsible for low-level communications, sockets, and multiplexing.

- **Tasks:**
  - Create the main `Server` class.
  - Initialization: `socket()`, `setsockopt()`, `fcntl(fd, F_SETFL, O_NONBLOCK)`, `bind()`, and `listen()`.
  - Manage the main loop using `poll()` (or `select()`, `epoll()`, `kqueue()`).
  - Accept new connections with `accept()`.
  - Receive (`recv()`) raw data from clients.
  - Send (`send()`) formatted data to clients.
  - Properly handle disconnections (socket closure, `pollfd` cleanup).
- **Independent Test:** Build a server program that accepts multiple connections via `netcat` or `hexchat` and prints everything received (Echo Server).

### 👤 Person 2: Parser & Buffer Manager (Protocol & Dispatcher)

Responsible for reassembling fragmented TCP data and interpreting the IRC protocol.

- **Tasks:**
  - **Buffer Management:** Store data received from Person 1. TCP may fragment messages, so data must accumulate in a buffer (`std::string`) until the `\r\n` (CRLF) terminator is found.
  - **Parsing:** Once a complete line is isolated, analyze it (e.g., `PRIVMSG #1337 :salam`) to extract: the prefix (optional), the command, and the parameters.
  - **Dispatcher:** Implement a system (e.g., `std::map<std::string, void (Server::*)(Client&, std::vector<std::string>)>`) to bind a command string (e.g., "JOIN") to its execution function.
- **Independent Test:** Write a `main()` that takes complex strings — sometimes split in half — and verifies the parser reassembles them correctly and extracts the right arguments.

### 👤 Person 3: Business Logic (State, Channels, Users & Commands)

Responsible for IRC rules, channels, and command execution.

- **Tasks:**
  - Create the `Client` (or `User`) class: store the FD, nickname, username, authentication state, and joined channels.
  - Create the `Channel` class: store the name, topic, member clients, operators, and modes (`+i`, `+t`, `+k`, `+o`, `+l`).
  - Implement the logic for the commands required by the subject:
    - Connection: `PASS`, `NICK`, `USER`
    - Channels: `JOIN`, `PART`, `TOPIC`, `NAMES`
    - Messages: `PRIVMSG`
    - Operators: `KICK`, `INVITE`, `MODE`
  - Handle and format IRC numeric replies (e.g., `403 ERR_NOSUCHCHANNEL`, `001 RPL_WELCOME`).
- **Independent Test:** Set up a mocked environment with fake clients and channels in memory, then run the business functions to verify state changes correctly (e.g., a user cannot `KICK` if they are not an operator).

## Integration Order

1.  **Phase 1 (Isolated Development):** Each person works on their part with separate test `main()` files.
2.  **Phase 2 (Network + Parser Integration):** P1's network server forwards received data to P2's parser.
3.  **Phase 3 (Full Integration):** P2's parser calls P3's business commands. P3 uses P1's send interface to reply to clients.

## Bonus (To do at the end)

- **IRC Bot:** A separate (or integrated) process that connects as a normal client and provides a service (game, stats, etc.).
- **File Transfer (DCC):** Implementation of the direct file transfer protocol between clients.
