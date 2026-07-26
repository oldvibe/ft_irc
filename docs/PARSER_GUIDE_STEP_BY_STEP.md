# ft_irc Parser: Step-by-Step Learning Guide

This guide explains the parser part as it exists in the current merged project.
It tells you exactly where to start reading, where your responsibility finishes,
and how every parser file is connected to the network and business logic.

## 1. The shortest possible mental model

The parser pipeline does this:

```text
raw TCP bytes
    -> complete IRC lines
    -> structured IrcMessage objects
    -> command handler lookup
    -> business command execution
```

Your parser part begins when Person 1 gives you the exact bytes returned by
`recv()`. It finishes when you either:

- dispatch a valid `IrcMessage` to the correct handler; or
- report that the line or command cannot be handled.

Your part does **not** decide whether a password is correct, whether a user may
join a channel, or whether someone is a channel operator. Those are business
rules handled after parsing.

## 2. Start here and finish here

There are two useful orders: the order in which you should **learn** the code,
and the order in which the code runs at **runtime**.

### Recommended learning order

Read the files in this exact order:

1. `inc/irc-message.hpp`
2. `tests/parser_tests.cpp`, especially `testLineParser()`
3. `inc/irc-parser.hpp`
4. `srcs/irc-parser.cpp`
5. `inc/irc-buffer-manager.hpp`
6. `srcs/irc-buffer-manager.cpp`
7. `inc/irc-protocol.hpp`
8. `srcs/irc-protocol.cpp`
9. `inc/command-dispatcher.hpp`
10. `CommandExecutor.hpp`
11. `CommandExecutor.cpp`
12. `srcs/network-server.cpp`, especially `process_existing_client()`
13. `tests/integration_tests.cpp`

Why this order? First you learn what the final parsed result looks like. Then
you learn how one complete line is parsed. After that, you add the harder TCP
fragmentation problem and finally connect everything to the server.

### Fast navigation in the current code

Line numbers can move after later edits, so remember the function names too.

| What to inspect | Current location |
|---|---|
| Parsed result structure | `inc/irc-message.hpp:7` |
| Parse one complete line | `srcs/irc-parser.cpp:53` |
| Reassemble TCP fragments | `srcs/irc-buffer-manager.cpp:11` |
| Combine buffer and parser | `srcs/irc-protocol.cpp:7` |
| Find and call a handler | `inc/command-dispatcher.hpp:35` |
| Bind all supported commands | `CommandExecutor.cpp:13` |
| Receive and enter the parser | `srcs/network-server.cpp:201` |
| Call `protocol.consume()` | `srcs/network-server.cpp:229` |
| Dispatch parsed messages | `srcs/network-server.cpp:236` |
| Erase parser state on disconnect | `srcs/network-server.cpp:419` |
| Independent parser examples | `tests/parser_tests.cpp:31` |
| Full integration harness | `tests/integration_tests.cpp:137` |

The final parser/dispatcher boundary is
`CommandDispatcher::dispatch()`. Everything inside `cmd_join()`,
`cmd_privmsg()`, and the other `cmd_*` functions is downstream business logic.

### Actual runtime order

At runtime the order is different:

1. `NetworkServer::process_existing_client()` receives raw bytes.
2. `IrcProtocol::consume()` accepts those bytes.
3. `IrcBufferManager::append()` reconstructs complete CRLF lines.
4. `IrcParser::parseLine()` converts each line into an `IrcMessage`.
5. `CommandDispatcher::dispatch()` finds the matching command handler.
6. `CommandExecutor` adapts the parsed message to the business functions.
7. A function such as `cmd_join()` or `cmd_privmsg()` applies IRC rules.
8. Replies travel back through `Client::sendMsg()` and the network output queue.

## 3. Complete relationship diagram

```mermaid
flowchart TD
    A["poll reports readable client"] --> B["recv returns exact byte count"]
    B --> C["NetworkServer process_existing_client"]
    C --> D["IrcProtocol consume"]
    D --> E["IrcBufferManager append"]
    E --> F{"Complete CRLF line?"}
    F -- "No" --> G["Keep bytes in that client buffer"]
    F -- "Yes" --> H["Return line without CRLF"]
    H --> I["IrcParser parseLine"]
    I --> J{"Valid syntax?"}
    J -- "No" --> K["IrcInvalidLine or oversized count"]
    J -- "Yes" --> L["IrcMessage"]
    L --> M["CommandDispatcher dispatch"]
    M --> N{"Handler exists?"}
    N -- "No" --> O["NetworkServer sends numeric 421"]
    N -- "Yes" --> P["CommandExecutor adapter"]
    P --> Q["cmd PASS JOIN PRIVMSG MODE and others"]
    Q --> R["Client sendMsg"]
    R --> S["NetworkServer queued POLLOUT"]
    S --> T["send reply to client"]
```

## 4. Your core files versus integration files

### Core parser files: understand these completely

| File | Main responsibility |
|---|---|
| `inc/irc-message.hpp` | Defines the structured result of parsing. |
| `inc/irc-buffer-manager.hpp` | Declares per-client TCP buffering state. |
| `srcs/irc-buffer-manager.cpp` | Reassembles fragments and extracts CRLF lines. |
| `inc/irc-parser.hpp` | Declares syntax rules, limits, and parse errors. |
| `srcs/irc-parser.cpp` | Parses one already-complete IRC line. |
| `inc/irc-protocol.hpp` | Declares the facade joining buffering and parsing. |
| `srcs/irc-protocol.cpp` | Feeds complete lines into the parser and groups results. |
| `inc/command-dispatcher.hpp` | Maps command names to member-function handlers. |
| `tests/parser_tests.cpp` | Proves the parser works independently. |

### Integration files: understand the boundary

| File | Why it matters to your part |
|---|---|
| `srcs/network-server.cpp` | Calls your protocol with exact `recv()` bytes. |
| `inc/network-server.hpp` | Owns one persistent `IrcProtocol` and dispatcher. |
| `CommandExecutor.hpp/.cpp` | Connects dispatcher handlers to Person 3's functions. |
| `tests/integration_tests.cpp` | Tests parser, dispatcher, commands, and replies together. |
| `Client.cpp` | Sends handler replies back through Person 1's output queue. |

### Files that are not parser logic

- `Commands.cpp`: registration, channel, message, and mode rules.
- `Channel.cpp`: channel members, operators, invitations, modes, and topic.
- `Replies.cpp`: numeric IRC reply formatting.
- Socket creation, `poll()`, `accept()`, and `send()`: Person 1's network work.

You need to understand their interfaces, but you should not mix their rules into
`IrcParser` or `IrcBufferManager`.

## 5. First concept: TCP is a byte stream

TCP does not preserve IRC message boundaries. One call to `recv()` can return:

- half of one IRC command;
- exactly one command;
- several commands together;
- the final part of one command plus the beginning of another;
- only `\r`, while the next call returns `\n`.

For example, the client sends this logical IRC message:

```text
PRIVMSG #1337 :salam labas\r\n
```

Person 1 might receive it as three chunks:

```text
Chunk 1: "PRIVMSG #13"
Chunk 2: "37 :salam labas\r"
Chunk 3: "\n"
```

The parser must not parse chunks 1 or 2. It waits until chunk 3 completes the
`\r\n` delimiter.

The opposite can also happen:

```text
"NICK neo\r\nUSER neo 0 * :Neo User\r\nJOIN #1337\r\n"
```

One chunk contains three commands, so the protocol must return three messages
in the same order.

## 6. File 1: `IrcMessage` is your output model

Open `inc/irc-message.hpp` first. The result has only three fields:

```cpp
struct IrcMessage
{
    std::string prefix;
    std::string command;
    std::vector<std::string> parameters;
};
```

Example input:

```text
:neo!user@host PRIVMSG #1337 :salam labas
```

Expected object:

```text
prefix        = "neo!user@host"
command       = "PRIVMSG"
parameters[0] = "#1337"
parameters[1] = "salam labas"
```

Important details:

- The optional leading `:` is not stored in `prefix`.
- Commands are normalized to uppercase.
- The leading `:` of a trailing parameter is not stored.
- Spaces inside the trailing parameter are preserved.
- A client-supplied prefix is syntax only. The server trusts the socket fd for
  identity and permissions, never this prefix.

Before reading algorithms, open `testLineParser()` in
`tests/parser_tests.cpp`. It shows the expected object more quickly than the
implementation does.

## 7. File 2: parse one complete line

The public entry point is:

```cpp
IrcParseResult IrcParser::parseLine(const std::string &line);
```

This function expects a complete line **without** its final `\r\n`.

The simplified IRC grammar used here is:

```text
[":" prefix spaces] command [spaces parameter ...] [spaces ":" trailing text]
```

### `parseLine()` algorithm

Read `srcs/irc-parser.cpp` in this order:

1. Reject a line longer than 510 bytes.
2. Reject embedded NUL, CR, or LF bytes.
3. Skip leading spaces.
4. If the first character is `:`, extract the optional prefix.
5. Extract and validate the command.
6. Normalize the command to uppercase.
7. Extract up to 15 parameters.
8. When a parameter starts with `:`, store everything after it as one trailing
   parameter and stop splitting.
9. Mark the parse result successful.

### Middle parameter versus trailing parameter

Input:

```text
PRIVMSG #1337 salam labas
```

Result:

```text
parameters = ["#1337", "salam", "labas"]
```

Input:

```text
PRIVMSG #1337 :salam labas
```

Result:

```text
parameters = ["#1337", "salam labas"]
```

The colon means: “everything after this belongs to one final parameter.”

### Valid commands

The current parser accepts:

- alphabetic commands such as `NICK`, `join`, and `PRIVMSG`;
- exactly three digits for numeric replies such as `001`.

It rejects commands such as `N1CK`.

## 8. File 3: reconstruct complete lines per client

The main function is:

```cpp
IrcBufferFeedResult IrcBufferManager::append(
    int clientFd, const char *data, std::size_t length);
```

The buffer manager has a map:

```text
client fd -> ClientBuffer
```

Every client needs independent state. If fd 20 sends `"NICK al"` and fd 21
sends `"NICK bob\r\n"`, fd 21 must produce Bob's message immediately while fd
20 still keeps `"NICK al"` pending.

### `ClientBuffer` state

- `pending`: bytes received but not yet completed by CRLF.
- `discarding`: true while ignoring the rest of an oversized line.
- `previousWasCarriageReturn`: helps find CRLF while discarding.

### `append()` algorithm

For every byte returned by `recv()`:

1. Select the state using `buffers[clientFd]`.
2. If discarding an oversized line, ignore bytes until CRLF.
3. Otherwise append the byte to `pending`.
4. If the final two bytes are CRLF, return the line without CRLF.
5. If the line exceeds 510 bytes, count it once and discard until its CRLF.
6. Preserve any incomplete bytes for the next call.

### Why only CRLF counts

IRC uses `\r\n`. A single `\n` does not finish a message in this project.
This prevents ambiguous or incorrectly framed input.

### The 510-byte rule

An IRC wire message may use 512 bytes including the final two-byte CRLF.
Therefore the content limit is:

```text
512 total - 2 delimiter bytes = 510 content bytes
```

After an oversized line, the manager must recover. It discards only that bad
line, stops at its CRLF, then processes the next valid command normally.

### Disconnect cleanup

When a client leaves, this must run:

```cpp
protocol.removeClient(clientFd);
```

Otherwise an incomplete command could remain associated with an fd that the OS
later reuses for a different client. The live server performs this cleanup in
`NetworkServer::disconnected_client()`.

## 9. File 4: `IrcProtocol` joins buffering and parsing

`IrcProtocol` is the facade Person 1 should call. Its main function is:

```cpp
IrcProtocolResult IrcProtocol::consume(
    int clientFd, const char *data, std::size_t length);
```

It does two jobs:

1. Call `bufferManager.append()` to obtain zero or more complete lines.
2. Call `IrcParser::parseLine()` once for every non-empty line.

Its result separates three outcomes:

```text
messages        valid structured IRC messages
invalidLines    complete lines with invalid syntax
oversizedLines  number of rejected overlong lines
```

The `IrcProtocol` object must live for the whole server lifetime. If it were
created inside `process_existing_client()`, its buffers would disappear after each
`recv()` and TCP fragmentation would fail.

In the current server it is correctly stored as the `protocol` member of
`NetworkServer`.

## 10. File 5: dispatcher

The dispatcher maps a normalized command string to a member-function pointer:

```cpp
typedef void (Receiver::*Handler)(Client &, const IrcMessage &);
```

Conceptually its map contains:

```text
"PASS"    -> CommandExecutor::pass
"NICK"    -> CommandExecutor::nick
"JOIN"    -> CommandExecutor::join
"PRIVMSG" -> CommandExecutor::privmsg
```

`bind()` adds a handler. `dispatch()` looks up `message.command` and calls the
member function. It returns `false` when no handler exists.

The dispatcher also normalizes case, so `join`, `JOIN`, and `JoIn` use the same
entry.

## 11. File 6: `CommandExecutor` is the adapter

The parser dispatcher expects member functions with this shape:

```cpp
void handler(Client &client, const IrcMessage &message);
```

Person 3's existing commands use free functions with more server state:

```text
Client + parameters + clients map + channels map + server name + password
```

`CommandExecutor` bridges those two interfaces. For example:

```text
parsed JOIN message
    -> CommandExecutor::join(client, message)
    -> cmd_join(client, message.parameters, clients, channels, server, password)
```

Normally, adding a new IRC command does not require changing the parser. You
bind a new name in `CommandExecutor::bindAll()`, add an adapter method, then add
the business handler.

## 12. Where the parser enters and leaves the live server

Open `NetworkServer::process_existing_client()` in `srcs/network-server.cpp`.

The important entry call is:

```cpp
IrcProtocolResult result = protocol.consume(
    sockclient_fd, buffer, static_cast<std::size_t>(bytes_readed));
```

Three details are essential:

1. It passes the `sockclient_fd`, so every client has independent buffering.
2. It passes the exact positive byte count returned by `recv()`.
3. It does not use `strlen()`, because received data is not guaranteed to be a
   NUL-terminated C string and may contain invalid NUL bytes that must be
   detected.

The exit call is:

```cpp
dispatcher.dispatch(command_executor, client, *message);
```

If dispatch returns `false`, the network layer sends numeric `421` for an
unknown command. If the protocol reports an oversized line, it sends numeric
`417`.

The protocol also records complete malformed lines in `invalidLines`. The
current live server does not send a numeric for those ordinary syntax errors;
it simply does not dispatch them. This policy belongs to the integration layer,
not to `IrcParser`.

The reverse output path is:

```text
command handler
    -> Client::sendMsg()
    -> ClientOutput::queueMessage()
    -> NetworkServer pending output
    -> poll reports POLLOUT
    -> send()
```

## 13. Trace one fragmented command from start to finish

Suppose fd 42 sends:

```text
PRIVMSG #1337 :salam labas\r\n
```

### Receive call 1

```text
data   = "PRIVMSG #13"
length = 11
fd     = 42
```

Result:

```text
buffer[42].pending = "PRIVMSG #13"
messages           = empty
```

### Receive call 2

```text
data = "37 :salam labas\r"
```

There is still no CRLF, so nothing is parsed.

### Receive call 3

```text
data = "\nPING :token\r\n"
```

The buffer manager now returns two lines:

```text
PRIVMSG #1337 :salam labas
PING :token
```

The parser produces:

```text
Message 1: command PRIVMSG, parameters ["#1337", "salam labas"]
Message 2: command PING, parameters ["token"]
```

The dispatcher calls `CommandExecutor::privmsg()` and then
`CommandExecutor::ping()` in that order.

## 14. Tests you must be able to explain

Run:

```bash
make test
```

Current expected result:

```text
All 112 parser checks passed
integration_tests: 167 checks passed
```

### Parser-only tests

```bash
make -C tests parser_tests
./tests/parser_tests
```

The parser tests cover:

| Test | What it proves |
|---|---|
| `testLineParser` | Prefix, command, middle/trailing parameters, numeric command. |
| `testInvalidLines` | Empty, invalid prefix/command/byte, and 15-parameter limit. |
| `testEmptyProtocolLineIsIgnored` | Empty CRLF lines do not create messages. |
| `testFragmentationAndPipelining` | Split input and many commands in one chunk. |
| `testIndependentClientBuffers` | One incomplete buffer per client fd. |
| `testOneByteAtATime` | Any TCP fragmentation pattern works. |
| `testOversizedLineRecovery` | 510-byte limit and recovery after a bad line. |
| `testDispatcher` | Bind, normalize, dispatch, unknown, and unbind behavior. |

### Integration tests

`tests/integration_tests.cpp` uses the real `IrcProtocol`, dispatcher,
`CommandExecutor`, clients, channels, and commands, but replaces the socket
output with `FakeClientOutput`.

Study `IntegrationHarness::consume()`. It is a smaller and easier-to-read version
of the live server's `process_existing_client()` path.

## 15. Manual test using `nc`

Terminal 1:

```bash
make
./ircserv 6667 secret
```

Terminal 2:

```bash
nc -C 127.0.0.1 6667
```

Then enter:

```irc
PASS secret
NICK parser1
USER parser1 0 * :Parser Student
PING :hello
JOIN #1337
PRIVMSG #1337 :salam
QUIT :done
```

`-C` tells compatible `nc` versions to send CRLF. If your `nc` does not support
it, use:

```bash
while IFS= read -r line; do printf '%s\r\n' "$line"; done | nc 127.0.0.1 6667
```

To intentionally test fragmentation:

```bash
{ printf 'PASS sec'; sleep 1; printf 'ret\r\nNICK split\r\n'; \
  printf 'USER split 0 * :Split Client\r\nPING :ok\r\n'; } \
  | nc 127.0.0.1 6667
```

## 16. Common parser mistakes

Do not make these mistakes:

1. Assuming one `recv()` equals one command.
2. Parsing a line before CRLF is complete.
3. Splitting the trailing parameter on spaces.
4. Keeping one global buffer instead of one buffer per fd.
5. Using `strlen(buffer)` instead of the exact `recv()` count.
6. Creating `IrcProtocol` inside the receive function.
7. Forgetting `removeClient(fd)` on disconnect.
8. Storing the final CRLF inside `IrcMessage` fields.
9. Trusting a client-supplied prefix as its identity.
10. Mixing channel/password/operator rules into syntax parsing.
11. Rejecting a command only because it arrived in several TCP chunks.
12. Failing to recover after one oversized line.
13. Accepting more than 15 parameters.
14. Treating a lone LF as the IRC delimiter.

## 17. How to debug the parser logically

For every bug, answer these questions in order:

1. What exact bytes and length did `recv()` return?
2. Which client fd owns them?
3. What was already in that fd's `pending` string?
4. Was a full CRLF found?
5. Which complete lines did the buffer manager return?
6. What `IrcParseResult` did each line produce?
7. What are the prefix, command, and parameters?
8. Did the dispatcher contain that normalized command?
9. Which `CommandExecutor` method ran?
10. Was the problem syntax parsing or business validation?

Do not jump directly from `recv()` to `cmd_privmsg()`. Following these ten
questions identifies exactly which layer owns the bug.

## 18. Correction-ready explanation

You should be able to explain the following without reading the code:

- TCP is a stream, so input must be accumulated across `recv()` calls.
- Buffer state is separate for every client fd.
- A message is complete only after CRLF.
- IRC content is limited to 510 bytes before CRLF.
- `IrcParser` parses only complete lines and never performs socket operations.
- A parsed message contains optional prefix, normalized command, and up to 15
  parameters.
- A colon starts the final parameter, which may contain spaces.
- `IrcProtocol` is persistent and connects buffering to line parsing.
- The dispatcher maps normalized command names to handlers.
- Unknown commands are reported by the integration layer, not guessed by the
  syntax parser.
- On disconnect, the server erases the fd's incomplete parser buffer.
- Client identity comes from the accepted socket and `Client` object, not an
  input prefix.

## 19. Your personal completion checklist

Use this as your final “start to finish” checklist:

- [ ] I can construct an `IrcMessage` by hand from an IRC line.
- [ ] I can explain middle parameters versus a trailing parameter.
- [ ] I can trace a command split across three `recv()` calls.
- [ ] I can trace three commands arriving in one `recv()` call.
- [ ] I can explain why buffers are indexed by client fd.
- [ ] I understand all fields of `ClientBuffer`.
- [ ] I can explain the 510-byte and 15-parameter limits.
- [ ] I know how oversized-line recovery works.
- [ ] I know why `IrcProtocol` must be a long-lived server member.
- [ ] I can explain the dispatch member-function pointer signature.
- [ ] I can show how `CommandExecutor` connects Person 2 to Person 3.
- [ ] I can point to `protocol.consume()` in `process_existing_client()`.
- [ ] I can point to `protocol.removeClient()` in disconnect cleanup.
- [ ] I can run and explain every parser test.
- [ ] I can register two real `nc` clients and send a channel message.

When every box is checked, you understand the complete parser responsibility
from the first raw TCP byte to the selected IRC command handler.
