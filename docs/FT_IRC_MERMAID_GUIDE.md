# ft_irc visual guide (Mermaid)

Paste each `mermaid` block separately into Mermaid AI or Mermaid Live. The first
diagram gives the global picture; the following diagrams zoom into Person 2's
parser path and the IRC rules behind it.

## 1. Global ft_irc architecture

```mermaid
flowchart LR
    IRC["IRC client<br/>irssi / HexChat / nc"]

    subgraph SERV["ircserv process - one non-blocking event loop"]
        direction LR

        subgraph P1["Person 1 - Network engine"]
            SOCKET["listening socket"]
            POLL["poll() watches all fds"]
            RECV["recv(fd, bytes, size)"]
            OUT["per-client output queue"]
            SEND["send() when POLLOUT"]
            SOCKET --> POLL --> RECV
            OUT --> SEND
        end

        subgraph P2["Person 2 - Protocol layer"]
            STREAM["IrcProtocol::consume(fd, bytes, count)"]
            BUFFER["IrcBufferManager<br/>one pending buffer per fd"]
            PARSER["IrcParser<br/>prefix + command + parameters"]
            MESSAGE["IrcMessage"]
            DISPATCH["CommandDispatcher<br/>command -> handler"]
            STREAM --> BUFFER -->|"complete CRLF line"| PARSER
            PARSER -->|"valid"| MESSAGE --> DISPATCH
            PARSER -->|"invalid"| BAD["parse error / ignore safely"]
        end

        subgraph P3["Person 3 - IRC business logic"]
            CLIENT["Client state<br/>fd, nick, user, registered"]
            CHANNEL["Channel state<br/>members, operators, modes"]
            HANDLER["PASS / NICK / USER / JOIN / PRIVMSG<br/>KICK / INVITE / TOPIC / MODE"]
            REPLY["IRC replies and numeric errors"]
            HANDLER --> CLIENT
            HANDLER --> CHANNEL
            HANDLER --> REPLY
        end

        RECV -. "integration call with exact recv byte count" .-> STREAM
        DISPATCH -. "calls the matching function" .-> HANDLER
        REPLY --> OUT
    end

    IRC -->|"TCP byte stream"| SOCKET
    SEND -->|"TCP replies ending in CRLF"| IRC

    classDef network fill:#dbeafe,stroke:#2563eb,color:#111827
    classDef protocol fill:#fef3c7,stroke:#d97706,color:#111827
    classDef logic fill:#dcfce7,stroke:#16a34a,color:#111827
    class SOCKET,POLL,RECV,OUT,SEND network
    class STREAM,BUFFER,PARSER,MESSAGE,DISPATCH,BAD protocol
    class CLIENT,CHANNEL,HANDLER,REPLY logic
```

Important idea: TCP gives a stream of bytes, not one IRC command per `recv()`.
The three layers must therefore remain separate:

- Person 1 owns sockets and raw input/output.
- Person 2 turns raw bytes into structured `IrcMessage` values and selects a
  handler.
- Person 3 validates IRC rules, changes client/channel state, and builds replies.

## 2. Why the per-client buffer is required

```mermaid
sequenceDiagram
    autonumber
    participant C as IRC client
    participant N as Person 1: NetworkServer
    participant B as Person 2: IrcBufferManager
    participant P as Person 2: IrcParser
    participant D as CommandDispatcher
    participant H as Person 3: command handler

    Note over C,H: The client sends: PRIVMSG #1337 :salam\r\n
    C->>N: TCP packet/chunk 1: "PRIVMSG #13"
    N->>B: append(fd=7, bytes, 11)
    B-->>N: no complete line yet

    C->>N: TCP packet/chunk 2: "37 :salam\r"
    N->>B: append(fd=7, bytes, 10)
    B-->>N: no complete line yet

    C->>N: TCP packet/chunk 3: "\nNICK neo\r\n"
    N->>B: append(fd=7, bytes, 12)
    B-->>P: "PRIVMSG #1337 :salam"
    P-->>D: command=PRIVMSG, params=[#1337, salam]
    D->>H: Server::privmsg(client, message)
    B-->>P: "NICK neo"
    P-->>D: command=NICK, params=[neo]
    D->>H: Server::nick(client, message)

    Note over B: fd 7 keeps only the unfinished tail.<br/>Every other fd has a different buffer.
```

The reverse situation is also valid: one `recv()` can contain many complete IRC
commands. The buffer loop must extract all of them, not only the first one.

## 3. Exact Person 2 processing algorithm

```mermaid
flowchart TD
    START["consume(clientFd, data, bytesRead)"] --> LOOKUP["Find/create buffer state for this fd"]
    LOOKUP --> BYTE{"More bytes in this recv chunk?"}
    BYTE -->|"no"| RETURN["Return parsed messages + errors"]
    BYTE -->|"yes"| DISCARD{"Currently discarding an oversized line?"}

    DISCARD -->|"yes"| ENDLONG{"Found CRLF?"}
    ENDLONG -->|"no"| BYTE
    ENDLONG -->|"yes"| RECOVER["Leave discard mode"] --> BYTE

    DISCARD -->|"no"| APPEND["Append this byte to this fd's pending string"]
    APPEND --> COMPLETE{"Pending string ends with CRLF?"}
    COMPLETE -->|"yes"| CUT["Remove CRLF and isolate one line"]
    CUT --> PARSE["IrcParser::parseLine(line)"]
    PARSE --> VALID{"Valid IRC syntax?"}
    VALID -->|"yes"| EMIT["Emit IrcMessage"] --> BYTE
    VALID -->|"no"| ERROR["Record parse error safely"] --> BYTE

    COMPLETE -->|"no"| LIMIT{"Can this line still fit in 510 bytes?"}
    LIMIT -->|"yes"| BYTE
    LIMIT -->|"no"| TOOLONG["Clear pending data, enter discard mode,<br/>wait for this line's CRLF"] --> BYTE

    classDef good fill:#dcfce7,stroke:#16a34a,color:#111827
    classDef warn fill:#fee2e2,stroke:#dc2626,color:#111827
    class EMIT,RECOVER good
    class ERROR,TOOLONG warn
```

Never make `IrcProtocol` a local variable inside `process_existing_client()`.
It must live as long as the server, otherwise every new `recv()` loses the
unfinished tail from the previous call.

## 4. IRC line grammar used by the parser

```mermaid
flowchart LR
    LINE["one complete line without CRLF"] --> PREFIX{"First non-space byte is ':'?"}
    PREFIX -->|"yes"| PVAL["prefix = text until SPACE<br/>example: nick!user@host"]
    PREFIX -->|"no"| COMMAND
    PVAL --> COMMAND["command = next token<br/>letters or exactly 3 digits<br/>normalized to uppercase"]
    COMMAND --> PARAMS{"More tokens?"}
    PARAMS -->|"normal token"| MIDDLE["middle parameter<br/>ends at SPACE"] --> PARAMS
    PARAMS -->|"token starts with ':'"| TRAIL["trailing parameter<br/>remove first ':' and keep all remaining spaces"]
    PARAMS -->|"none"| DONE["IrcMessage"]
    TRAIL --> DONE

    EX1["PRIVMSG #1337 :salam labas"] -.-> OUT1["prefix = empty<br/>command = PRIVMSG<br/>parameters[0] = #1337<br/>parameters[1] = salam labas"]
    EX2[":neo!u@h JOIN #42"] -.-> OUT2["prefix = neo!u@h<br/>command = JOIN<br/>parameters[0] = #42"]
```

The colon has two different meanings:

- At the beginning of the line, it introduces the optional prefix.
- At the beginning of a parameter, it introduces the final trailing parameter;
  that parameter may contain spaces and additional colons.

The prefix is syntax, not authentication. A command handler must identify the
sender through the `Client` associated with the socket fd and must never grant
permissions based on a prefix supplied by that socket.

## 5. Dispatcher: protocol versus business logic

```mermaid
flowchart LR
    SETUP["Server startup"] --> B1["bind PASS -> Server::pass"]
    SETUP --> B2["bind JOIN -> Server::join"]
    SETUP --> B3["bind PRIVMSG -> Server::privmsg"]
    B1 --> MAP[("map: uppercase command -> member function")]
    B2 --> MAP
    B3 --> MAP

    MSG["IrcMessage from parser"] --> FIND["look up message.command"]
    FIND --> FOUND{"handler exists?"}
    FOUND -->|"yes"| CALL["Call handler with Client and IrcMessage"]
    FOUND -->|"no"| UNKNOWN["Person 3 sends 421 ERR_UNKNOWNCOMMAND"]

    CALL --> RULES["Handler checks registration,<br/>permissions, channel membership, modes..."]
    RULES --> STATE["Update Client / Channel state"]
    RULES --> RESPONSE["Queue protocol response through Person 1"]
```

The dispatcher does not implement `JOIN`, `PRIVMSG`, or channel rules. It only
selects the correct Person 3 function. This prevents protocol parsing from becoming
coupled to channel/user state.

## 6. Typical client lifecycle

```mermaid
stateDiagram-v2
    [*] --> Connected: accept() creates fd
    Connected --> HasPassword: valid PASS
    Connected --> Connected: invalid/missing PASS
    HasPassword --> HasIdentity: valid NICK and USER (either order)
    HasIdentity --> Registered: server sends 001 welcome

    Registered --> InChannel: JOIN #channel
    InChannel --> InChannel: PRIVMSG / TOPIC / MODE / INVITE / KICK
    InChannel --> Registered: PART or KICK removes membership
    Registered --> Disconnected: QUIT / EOF / socket error
    InChannel --> Disconnected: QUIT / EOF / socket error
    Connected --> Disconnected: QUIT / EOF / socket error

    Disconnected --> [*]: remove client, memberships,<br/>parser buffer, pollfd, output queue; close fd
```

Registration and channel permission checks belong to Person 3. Person 2 parses and
dispatches the commands even when they arrive before registration; the command
handler decides whether they are allowed and which numeric error to return.

## 7. Classes and ownership in this branch

```mermaid
classDiagram
    class NetworkServer {
        -pollfd clients_Pfds[]
        -map pending_writes
        +process_existing_client()
        +send_response()
        +disconnected_client()
    }

    class IrcProtocol {
        -IrcBufferManager bufferManager
        +consume(fd, data, length) IrcProtocolResult
        +removeClient(fd)
        +pendingSize(fd) size_t
    }

    class IrcBufferManager {
        -map buffers
        +append(fd, data, length) IrcBufferFeedResult
        +removeClient(fd)
        +isDiscarding(fd) bool
    }

    class IrcParser {
        +parseLine(line) IrcParseResult$
        +normalizeCommand(command) string$
        +errorMessage(error) char*$
    }

    class IrcMessage {
        +string prefix
        +string command
        +vector parameters
    }

    class CommandDispatcher {
        -map handlers
        +bind(command, handler) bool
        +dispatch(receiver, client, message) bool
        +unbind(command) bool
    }

    class Client {
        +int fd
        +string nickname
        +string username
        +bool registered
    }

    class Channel {
        +string name
        +members
        +operators
        +modes
    }

    NetworkServer ..> IrcProtocol : passes recv bytes
    IrcProtocol *-- IrcBufferManager
    IrcProtocol ..> IrcParser : parses complete lines
    IrcParser ..> IrcMessage : creates
    CommandDispatcher ..> IrcMessage : reads command
    CommandDispatcher ..> Client : passes to handler
    Client "many" -- "many" Channel : membership
    NetworkServer ..> Client : fd lookup
```

Solid ownership in the current Person 2 code is `IrcProtocol` owning
`IrcBufferManager`. Dotted arrows are integration dependencies; the networking and
business-logic files remain owned by the other teammates.

## Prompt for Mermaid AI

If Mermaid AI asks for a natural-language prompt instead of Mermaid source, use:

> Create a detailed but beginner-friendly architecture diagram for a C++98 42
> ft_irc server. Show an IRC client sending a TCP byte stream to one non-blocking
> poll() event loop. Split the server into three colored layers: Person 1 network
> engine (socket, accept, recv with exact byte count, per-client send queue,
> POLLOUT/send), Person 2 protocol layer (IrcProtocol, a separate pending std::string
> per client fd, CRLF extraction, 510-byte line limit and oversized-line recovery,
> IrcParser extracting optional prefix, uppercase command and at most 15 parameters,
> IrcMessage, and a map-based CommandDispatcher), and Person 3 business logic
> (Client, Channel, registration, JOIN/PRIVMSG/KICK/INVITE/TOPIC/MODE, numeric
> replies). Emphasize that TCP fragments do not equal IRC messages: one command can
> span several recv calls and one recv can contain several commands. Show replies
> flowing from command handlers to Person 1's output queue and back to the client.
> Show disconnect cleanup removing the parser buffer, client/channel state, pollfd,
> pending writes, and closing the fd. Use clear labels, numbered flow arrows, and a
> legend for ownership.

## References

- [RFC 2812, section 2.3: Messages](https://www.rfc-editor.org/rfc/rfc2812#section-2.3)
  defines prefix/command/parameters, CRLF framing, the 15-parameter maximum, and
  the 512-byte total line limit.
- [The networking overview supplied with this task](https://medium.com/@afatir.ahmedfatir/small-irc-server-ft-irc-42-network-7cee848de6f9)
  is useful background for sockets, non-blocking mode, `poll()`, `accept()`, and
  `recv()`. Treat your current 42 subject PDF and correction sheet as authoritative
  when they differ from a tutorial.
