# Network Engine Compatibility Guide

This file explains how the original `network-engine` work fits into the full
IRC server. The familiar network names are now the canonical names in
`NetworkServer`; the parser and business logic are connected around them.

## Familiar startup flow

`main.cpp` keeps the original sequence:

```cpp
signal_setup();
NetworkServer Server(argv);
Server.server_socket();
Server.poll_clients();
```

`NetworkServer::run()` is retained as a convenience adapter for code that used
the integrated entry point.

## Familiar state names

| Network-engine name | Purpose in the integrated server |
|---|---|
| `server_infos` | Listening address bound to `INADDR_ANY`. |
| `server_infos_len` | Size passed to `bind()`. |
| `client_infos` | Address filled by the single `accept()` call. |
| `client_infos_len` | Size passed to `accept()`. |
| `usersXinfos` | Client fd to printable IP address. |
| `pending_writes` | Unsent bytes for every client. |
| `Clients_Poll_Fds` | Listening fd and client fds watched by `poll()`. |
| `Listening_Socket_Fd` | Listening socket descriptor. |
| `port` | Validated command-line port. |
| `password` | IRC server password. |
| `stop_signal` | Signal-safe shutdown flag. |

The additional `clients`, `channels`, `protocol`, `command_executor`,
and `dispatcher` members are the connection points to the other teammates'
parts. They do not replace or duplicate the network state.

## Familiar method names and responsibilities

| Method | What it now does |
|---|---|
| `parse_input` | Validates and stores port and password. |
| `SetServerInfosStruct` | Builds the all-interfaces listening address. |
| `server_socket` | Creates, configures, binds, listens, and inserts the listener. |
| `Poll_Vector_Insert` | Adds exactly one initialized `pollfd`. |
| `poll_clients` | Owns the project's only `poll()` call. |
| `check_revents` | Routes each readiness event. |
| `process_new_client` | Makes one `accept()` call and creates the IRC `Client`. |
| `process_existing_client` | Makes one `recv()` call, then enters the parser. |
| `send_response` | Queues bytes and enables `POLLOUT`; it never calls `send()`. |
| `flush_pending_writes` | Makes one `send()` call and preserves any unsent suffix. |
| `disconnected_client` | Removes all network, parser, client, channel, and invite state. |
| `print_logs` | Logs accepted and closed connections with their IP address. |

## Where the parser joins

```text
poll_clients
  -> check_revents
  -> process_existing_client
  -> protocol.consume
  -> dispatcher.dispatch
  -> CommandExecutor
  -> cmd_pass / cmd_join / cmd_privmsg / ...
```

`process_existing_client` must pass the exact positive byte count returned by
`recv()`. The long-lived `protocol` member stores incomplete CRLF-delimited
input separately for every fd.

## How replies return to the network engine

```text
command handler
  -> Client::sendMsg
  -> ClientOutput::queueMessage
  -> NetworkServer::send_response
  -> pending_writes
  -> next POLLOUT
  -> flush_pending_writes
```

`queueMessage` is only a small adapter required by the shared `ClientOutput`
interface. `send_response` remains the recognizable network-engine function.

## Correction-sheet rules kept inside the familiar methods

- There is exactly one `poll()` call, inside `poll_clients`.
- One listener event permits one `accept()` call.
- One readable event permits one `recv()` call.
- One writable event permits one `send()` call.
- No `errno == EAGAIN` loop follows those socket calls.
- Both sockets use exactly `fcntl(fd, F_SETFL, O_NONBLOCK)`.
- Partial output remains in `pending_writes` until another `POLLOUT`.

Do not restore the old receive or send bodies from the standalone branch. The
old receive body stopped before calling the parser, while the old send loop
could make several `send()` calls after only one `poll()` event. The names
are preserved, but the integrated bodies are the correction-ready versions.

## Safe edit boundaries

- Network teammate: socket setup, poll events, connection lifecycle, and output
  queue mechanics in `srcs/network-server.cpp`.
- Parser teammate: `inc/irc-*.hpp`, `srcs/irc-*.cpp`, and dispatcher parsing
  behavior.
- Business teammate: `Client`, `Channel`, commands, and numeric replies.

When changing a boundary, run `make test` and a live multi-client test before
pushing.
