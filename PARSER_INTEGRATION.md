# Parser integration contract

The parser is independent from the socket engine and from command business logic.
It consumes the exact bytes returned by `recv()`, keeps one incomplete buffer per
file descriptor, and returns every complete IRC message found in that chunk.

## Network boundary

Keep one `IrcProtocol` instance alive for the lifetime of the server. Do not create
it inside the receive function, because that would discard fragmented messages.

```cpp
IrcProtocolResult batch = protocol.consume(
    sockclient_fd, buffer, static_cast<std::size_t>(bytes_readed));

for (std::vector<IrcMessage>::const_iterator it = batch.messages.begin();
     it != batch.messages.end(); ++it)
{
    // Resolve sockclient_fd to Person 3's Client, then dispatch *it.
}
```

Resolve the sender from `sockclient_fd`; never trust a client-supplied IRC prefix
as identity or as the source of permissions. The parser extracts a prefix because
it is part of IRC syntax, not because it authenticates the sender.

Use `bytes_readed`, not `strlen(buffer)`: `recv()` returns a byte count and the
protocol boundary should not depend on C-string termination.

On disconnect, release any incomplete data:

```cpp
protocol.removeClient(sockclient_fd);
```

`invalidLines` contains complete but malformed IRC lines. `oversizedLines` counts
lines rejected for exceeding the IRC maximum of 510 bytes before CRLF. Business
logic can decide whether to ignore them, send an error, or close the client.
An empty CRLF line is silently ignored, as required by the IRC message format.

## Dispatcher boundary

`CommandDispatcher` is a C++98 header-only template, so it can bind Person 3's
actual server and client types without either parser code or networking code
depending on those classes.

```cpp
CommandDispatcher<Server, Client> dispatcher;

dispatcher.bind("JOIN", &Server::join);
dispatcher.bind("PRIVMSG", &Server::privmsg);

if (!dispatcher.dispatch(server, client, message))
{
    // Person 3 can send ERR_UNKNOWNCOMMAND (421) here.
}
```

Each bound handler has this signature:

```cpp
void Server::join(Client &client, const IrcMessage &message);
```

The parser normalizes command names to uppercase. The dispatcher also performs
ASCII case normalization defensively.

## Independent test

Run the Person 2 test without changing the server's existing Makefile:

```sh
make -C tests test
```

The test covers split TCP chunks, a CRLF split between chunks, several commands
in one chunk, independent client buffers, prefixes, trailing parameters, invalid
input, the 15-parameter limit, oversized-line recovery, and command dispatch.
