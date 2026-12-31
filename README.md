# ft_irc

**A non-blocking IRC server built in C++98.**

ft_irc is a 42/1337 team systems-programming project implementing a server-side subset of the Internet Relay Chat protocol. It combines an event-driven TCP network layer, a streaming parser, a command dispatcher, and in-memory client/channel state without requiring a thread per connection.

## Quick start

Requirements: a POSIX-compatible environment with C++98-capable GCC or Clang, GNU Make, and optionally an IRC client or netcat for manual testing.

```sh
git clone https://github.com/oldvibe/ft_irc.git
cd ft_irc
make
make test
./ircserv 6667 demo-password
```

Arguments are the listening port and server password. Use an unused port and a test password. The server listens on all interfaces, so run it in a trusted local development environment.

In a second terminal, use a netcat implementation that supports CRLF (`-C`):

```sh
nc -C 127.0.0.1 6667
```

Type the following IRC messages, one per line:

```text
PASS demo-password
NICK Alice
USER alice 0 * :Alice Example
JOIN #test
PRIVMSG #test :Hello from ft_irc!
```

Open another connection with a different nickname to observe channel messaging. For a full manual test with two clients, permission checks, fragmented input, and bonus features, see [the verification guide](BONUS.md).

## Supported protocol surface

| Area | Commands / behavior |
| --- | --- |
| Registration | `PASS`, `NICK`, `USER` |
| Channel membership | `JOIN`, `PART`, `NAMES` |
| Messaging | `PRIVMSG` to a nickname or channel |
| Channel management | `TOPIC`, `MODE`, `KICK`, `INVITE` |
| Channel modes | `+i`, `+t`, `+k`, `+o`, `+l` |
| TCP framing | CRLF message boundaries and buffered partial input |
| Replies | Formatted IRC numeric responses and error messages |

IRC uses a stream transport: one read is not necessarily one command. The buffer manager accumulates bytes per connection and passes complete lines to the parser.

## Architecture

```mermaid
flowchart TD
    A[Client TCP socket] --> B[NetworkServer]
    B --> C[IrcProtocol]
    C --> D[IrcBufferManager]
    D --> E[IrcParser]
    E --> F[IrcCommandDispatcher]
    F --> G[CommandExecutor]
    G --> H[Client and Channel state]
    G --> I[ClientOutput]
    I --> J[NetworkServer output queue]
    J --> A
```

| Layer | Implementation |
| --- | --- |
| Network engine | `srcs/network-server.cpp`, `srcs/network-serverGS.cpp` |
| Stream framing and parser | `srcs/irc-buffer-manager.cpp`, `srcs/irc-parser.cpp` |
| Protocol and dispatch | `srcs/irc-protocol.cpp`, `inc/command-dispatcher.hpp` |
| IRC commands | `srcs/CommandExecutor.cpp`, `srcs/Commands.cpp` |
| Client/channel state | `srcs/Client.cpp`, `srcs/Channel.cpp` |
| Replies | `srcs/Replies.cpp`, `inc/ClientOutput.hpp` |
| Automated tests | `tests/` |
| Optional bot | `bonus/` |

The network layer owns socket I/O and queued responses. Protocol parsing and actual IRC business rules are separated so framing and command behavior can be tested independently of real sockets.

## Bonus features

Build the separately compiled IRC bot:

```sh
make bonus
./ft_irc_bot 127.0.0.1 6667 demo-password '#test' HelperBot
```

After registration and channel join, the bot responds to `!help`, `!roll`, and `!echo`. It also responds to server PING messages.

The server forwards CTCP DCC negotiation carried in private messages; the file content travels directly between clients, not through the server. See [BONUS.md](BONUS.md) and [bot architecture](docs/BOT_ARCHITECTURE.md) for setup and checks.

## Verification

```sh
make
make test
```

The current tests ran successfully in a Linux environment:

| Suite | Checks passed |
| --- | ---: |
| Parser and protocol | 112 |
| Business/integration | 364 |
| Network compatibility | 39 |
| **Total** | **515** |

The GitHub Actions workflow also defines strict C++98 build/test jobs for both GCC and Clang. These tests cover project protocol and integration behavior, not every IRC RFC requirement or production deployment condition.

Other Make targets: `make bonus`, `make clean`, `make fclean`, and `make re`.

## Technical documentation

- [Original three-person architecture and task distribution plan (English)](README_EN.md)
- [Parser integration contract](PARSER_INTEGRATION.md)
- [Parser guide](docs/PARSER_GUIDE_STEP_BY_STEP.md)
- [Network-engine compatibility guide](docs/NETWORK_ENGINE_COMPATIBILITY.md)
- [Architecture flowchart](docs/FT_IRC_COMPLETE_FLOWCHART.mmd)
- [Mermaid diagram guide](docs/FT_IRC_MERMAID_GUIDE.md)
- [Bonus and end-to-end testing](BONUS.md)

## Team and scope

Developed collaboratively in the 42/1337 curriculum. The original team plan divided responsibility into three parallel tracks: network engine, protocol/stream parser, and business logic (clients, channels, commands, and replies). Contributors recorded in Git history include Yasyn Nait Edderhm (oldvibe), Zakaria Jabir, and YahyaRa; the linked architecture plan documents the three team tracks. The project is an educational IRC server subset based on RFC 1459/2812, not a production chat service or a claim of full RFC compliance.
