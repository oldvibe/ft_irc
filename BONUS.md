# Testing ft_irc: mandatory part and bonus

Run every command from the project root (`ft_irc`).  Replace `secret` and
`6667` consistently if you choose a different password or free port.

## 1. Build and automated tests

```sh
make fclean
make
make test
```

Expected result: `ircserv` is created and the three test programs finish with
no failures.  The current suite reports 112 parser checks, 364 integration
checks, and 39 network compatibility checks.

## 2. Mandatory server test with netcat

Open three terminals.

**Terminal 1 — start the server**

```sh
./ircserv 6667 secret
```

Leave it running.  It listens on every interface.

**Terminal 2 — connect Alice**

```sh
nc -C 127.0.0.1 6667
```

`-C` makes netcat send IRC's required CRLF line endings.  Enter these lines,
one at a time:

```text
PASS secret
NICK Alice
USER alice 0 * :Alice Example
JOIN #test
```

You should receive numeric `001` after registration and JOIN/NAMES replies.

**Terminal 3 — connect Bob**

```sh
nc -C 127.0.0.1 6667
```

Enter:

```text
PASS secret
NICK Bob
USER bob 0 * :Bob Example
JOIN #test
```

Now test messaging.  In Alice's terminal enter:

```text
PRIVMSG #test :hello from Alice
PRIVMSG Bob :private hello
```

Bob must receive both messages.  To test channel-operator protection, try the
following as Bob (it should return numeric `482`):

```text
MODE #test +i
KICK #test Alice :test
```

Then run the same mode command as Alice, who is the first channel member and
therefore an operator.  It should succeed.

For a fragmented-command check, keep one `nc -C` connection open and send the
two fragments on that *same* connection.  In a separate shell this is a
convenient reproducible example:

```sh
{
  printf 'PASS secret\r\nNICK Fragment\r\nUSER fragment 0 * :Fragment User\r\nJOIN #test\r\n'
  sleep 1
  printf 'PRIVMSG #test :fragment'
  sleep 1
  printf 'ed message\r\n'
  sleep 1
} | nc -C 127.0.0.1 6667
```

The parser stores the first fragment and processes the command only after it
receives the final `\r\n`.

Stop the server with `Ctrl-C` after the checks.

## 3. Bonus: DCC file transfer

DCC is a direct client-to-client transfer: IRC carries the negotiation only.
Use two reference IRC clients (for example HexChat) connected to this server.
Register two different nicknames and join the same channel, or ensure each
nickname can send a private message to the other.

In the sender client, use its **Send File / DCC Send** menu action and choose a
small text file for the receiver.  In HexChat the equivalent command is:

```text
/dcc send <receiver-nick> /absolute/path/to/file.txt
```

Accept the transfer in the receiver client and verify the received file's name,
size, and contents.  The sender must advertise an IP address and port that the
receiver can reach; when testing on different machines, allow the DCC port in
the sender's firewall.  The server forwards the CTCP `DCC SEND` `PRIVMSG`
unchanged, while the file bytes travel directly between the two clients.

## 4. Bonus: IRC bot

The bot is split into a conventional interface and implementation:

- `bonus/IrcBot.hpp` — bot interface
- `bonus/IrcBot.cpp` — connection, protocol, and command implementation
- `bonus/irc_bot.cpp` — command-line entry point

Build it without changing the mandatory executable:

```sh
make bonus
```

Start `ircserv` in one terminal, then start the bot in a second terminal:

```sh
./ircserv 6667 secret
./ft_irc_bot 127.0.0.1 6667 secret '#bonus' HelperBot
```

In a third terminal connect with `nc -C 127.0.0.1 6667`, register a user, and
join the same channel:

```text
PASS secret
NICK Alice
USER alice 0 * :Alice Example
JOIN #bonus
```

Send each command below and check the bot's reply in that terminal:

```text
PRIVMSG #bonus :!help
PRIVMSG #bonus :!roll
PRIVMSG #bonus :!echo hello bot
```

Expected responses are the command list, a number from 1 to 6, and
`hello bot` respectively.  The bot also responds correctly to server `PING`
messages and joins only after receiving the welcome numeric (`001`).
