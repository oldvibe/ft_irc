# IRC Bot: concept and code guide

## Purpose

`ft_irc_bot` is a small, standalone IRC client.  It is not part of the
server process and it does not receive special privileges from `ircserv`.
It connects through a TCP socket exactly as a normal IRC client does, sends
the required registration commands, joins a channel, and reacts to simple
chat commands.

This design matches the ft_irc bonus requirement for a small IRC bot while
keeping the mandatory server independent from the bonus feature.

## Source layout

| File | Responsibility |
| --- | --- |
| `bonus/IrcBot.hpp` | Declares the `IrcBot` class and its public/private API. |
| `bonus/IrcBot.cpp` | Implements connection, IRC registration, receive buffering, command parsing, and replies. |
| `bonus/irc_bot.cpp` | Validates command-line arguments, creates the bot, and starts it. |

Build it with `make bonus`.  This produces `ft_irc_bot`; the mandatory
`make` target still produces only `ircserv`.

## Startup and registration flow

Run the bot like this:

```sh
./ft_irc_bot <host> <port> <password> <#channel> [nick]
```

For example:

```sh
./ft_irc_bot 127.0.0.1 6667 secret '#bonus' HelperBot
```

The runtime flow is:

```text
main
  -> validate port and channel
  -> IrcBot::connectToServer()
  -> IrcBot::registerWithServer()
       PASS <password>
       NICK <nick>
       USER <nick> 0 * :ft_irc helper bot
  -> IrcBot::run()
  -> receive server welcome (001)
  -> JOIN <#channel>
  -> wait for PING and PRIVMSG lines
```

The bot waits for numeric reply `001` before it sends `JOIN`.  This matters:
the server accepts channel commands only after a client is registered.

## Networking details

### `IrcBot::connectToServer`

This static method uses `getaddrinfo` so the host can be an IPv4 address,
IPv6 address, or hostname.  It iterates over the returned possible addresses,
creates a TCP socket, and returns the first socket that connects successfully.
It returns `-1` when no connection can be made.

### `IrcBot::sendLine`

IRC messages must end with `\r\n`.  `sendLine` adds this terminator and uses a
loop around `send()` so that a partially written message is completed before
the next message is sent.  It returns `false` if writing fails.

### `IrcBot::run` and `processPending`

TCP is a byte stream: one `recv()` call might contain part of an IRC line,
one whole line, or several lines.  `run()` appends every received chunk to
`_pending`.  `processPending()` extracts complete lines only when it finds the
IRC delimiter `\r\n` and leaves an incomplete final line in the buffer for the
next `recv()`.

This is the same essential buffering rule used by the server's IRC protocol
layer and prevents broken behavior when TCP fragments a command.

## Incoming message handling

`IrcBot::handleLine` handles two types of messages:

1. `PING <token>` from the server
   - The bot immediately sends `PONG <token>`.
   - This keeps the connection alive with IRC clients and servers that use
     keep-alive checks.

2. Welcome reply `001`
   - The bot sends `JOIN <channel>` once.
   - `_joined` prevents a duplicate join.

All other lines are passed to `handleCommand`.

## Chat commands

`handleCommand` only accepts lines shaped like this:

```text
:nickname!user@host PRIVMSG #configured-channel :<command>
```

Therefore the bot ignores private messages, commands in other channels, and
ordinary channel text.  The available commands are:

| Command | Response |
| --- | --- |
| `!help` | Lists the available bot commands. |
| `!roll` | Sends a random number from 1 through 6. |
| `!echo <text>` | Repeats the supplied text. |

Replies are sent by `say()`, which emits:

```text
PRIVMSG #configured-channel :<reply>
```

`say()` limits the reply text to 400 characters.  That keeps bot-generated
messages safely below IRC's normal line-size limit once the command prefix and
CRLF are included.

## Resource management and error handling

- `main()` validates the argument count, port range, and `#channel` format.
- `SIGPIPE` is ignored, so a closed peer does not terminate the bot during a
  write attempt.
- Connection and send failures return `false` or `-1` and cause a non-zero
  program exit.
- `main()` closes the socket before it exits.
- The bot uses no heap allocation directly; its strings manage their own
  storage using RAII.

## Extending the bot

To add a new command, add a condition in `IrcBot::handleCommand`, then use
`say()` for the response.  For example, a `!version` command would be:

```cpp
if (text == "!version")
    return say("ft_irc helper bot 1.0");
```

Keep new replies bounded in size, preserve the `\r\n` framing through
`sendLine`, and avoid adding server-only assumptions: the bot should always
remain a normal IRC client.
