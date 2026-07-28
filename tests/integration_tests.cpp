#include "Channel.hpp"
#include "Client.hpp"
#include "ClientOutput.hpp"
#include "CommandExecutor.hpp"
#include "irc-protocol.hpp"

#include <cstddef>
#include <iostream>
#include <map>
#include <string>
#include <vector>

static unsigned int gChecks = 0;
static unsigned int gFailures = 0;

static void check(bool condition, const char *expression,
                  const char *file, int line)
{
    ++gChecks;
    if (!condition)
    {
        ++gFailures;
        std::cerr << file << ':' << line << ": check failed: "
                  << expression << std::endl;
    }
}

#define CHECK(expression) check((expression), #expression, __FILE__, __LINE__)

class FakeClientOutput : public ClientOutput
{
public:
    virtual void queueMessage(int fd, const std::string &message)
    {
        _lines[fd].push_back(message);
    }

    const std::vector<std::string> &lines(int fd) const
    {
        LineMap::const_iterator found = _lines.find(fd);

        if (found == _lines.end())
            return _empty;
        return found->second;
    }

    bool contains(int fd, const std::string &needle) const
    {
        const std::vector<std::string> &sent = lines(fd);

        for (std::vector<std::string>::size_type i = 0;
             i < sent.size(); ++i)
        {
            if (sent[i].find(needle) != std::string::npos)
                return true;
        }
        return false;
    }

    std::size_t countContaining(int fd, const std::string &needle) const
    {
        const std::vector<std::string> &sent = lines(fd);
        std::size_t count = 0;

        for (std::vector<std::string>::size_type i = 0;
             i < sent.size(); ++i)
        {
            if (sent[i].find(needle) != std::string::npos)
                ++count;
        }
        return count;
    }

    bool allLinesUseCrlf(int fd) const
    {
        const std::vector<std::string> &sent = lines(fd);

        for (std::vector<std::string>::size_type i = 0;
             i < sent.size(); ++i)
        {
            if (sent[i].size() < 2
                || sent[i].compare(sent[i].size() - 2, 2, "\r\n") != 0)
                return false;
        }
        return true;
    }

    void clear(int fd)
    {
        _lines.erase(fd);
    }

    void clearAll()
    {
        _lines.clear();
    }

private:
    typedef std::map<int, std::vector<std::string> > LineMap;

    LineMap _lines;
    std::vector<std::string> _empty;
};

class IntegrationHarness
{
public:
    IntegrationHarness()
        : serverName("irc.test"), serverPassword("secret"),
          executor(clients, channels, serverName, serverPassword),
          _lastDispatched(0)
    {
        executor.bindAll(dispatcher);
    }

    ~IntegrationHarness()
    {
        for (ChannelMap::iterator channel = channels.begin();
             channel != channels.end(); ++channel)
            delete channel->second;
        channels.clear();

        for (ClientMap::iterator client = clients.begin();
             client != clients.end(); ++client)
            delete client->second;
        clients.clear();
    }

    Client &addClient(int fd)
    {
        Client *client = new Client(fd, &output);

        clients.insert(std::make_pair(fd, client));
        return *client;
    }

    bool consume(int fd, const std::string &bytes)
    {
        ClientMap::iterator client = clients.find(fd);
        IrcProtocolResult parsed;
        bool allHandled = true;

        CHECK(client != clients.end());
        if (client == clients.end())
            return false;

        parsed = protocol.consume(fd, bytes.data(), bytes.size());
        CHECK(parsed.invalidLines.empty());
        CHECK(parsed.oversizedLines == 0);
        _lastDispatched = parsed.messages.size();

        for (std::vector<IrcMessage>::const_iterator message
                 = parsed.messages.begin();
             message != parsed.messages.end(); ++message)
        {
            if (!dispatcher.dispatch(executor, *client->second, *message))
                allHandled = false;
        }
        return allHandled;
    }

    std::size_t lastDispatched() const
    {
        return _lastDispatched;
    }

    FakeClientOutput output;
    ClientMap clients;
    ChannelMap channels;
    std::string serverName;
    std::string serverPassword;
    IrcProtocol protocol;
    CommandExecutor executor;
    IrcCommandDispatcher dispatcher;

private:
    std::size_t _lastDispatched;
};

static void registerPassUserNick(IntegrationHarness &h, Client &client)
{
    const int fd = client.getFd();

    CHECK(h.consume(fd, "PASS sec"));
    CHECK(h.lastDispatched() == 0);
    CHECK(h.protocol.pendingSize(fd) == 8);

    CHECK(h.consume(fd, "ret\r\nUSER alice 0 * :Alice Example\r\nNI"));
    CHECK(h.lastDispatched() == 2);
    CHECK(client.hasPassOk());
    CHECK(client.hasUser());
    CHECK(!client.hasNick());
    CHECK(!client.isRegistered());
    CHECK(h.output.countContaining(fd, " 001 ") == 0);
    CHECK(h.protocol.pendingSize(fd) == 2);

    CHECK(h.consume(fd, "CK Alice\r\nPING :token-1\r\n"));
    CHECK(h.lastDispatched() == 2);
    CHECK(client.isRegistered());
    CHECK(client.hasWelcomed());
    CHECK(h.output.countContaining(fd, " 001 Alice ") == 1);
    CHECK(h.output.contains(fd, " PONG irc.test :token-1\r\n"));
    CHECK(h.protocol.pendingSize(fd) == 0);
    CHECK(h.output.allLinesUseCrlf(fd));

    CHECK(h.consume(fd, "NICK Alice2\r\nUSER alice 0 * :Again\r\n"));
    CHECK(h.output.countContaining(fd, " 001 ") == 1);
    CHECK(h.output.contains(fd, " 462 "));
}

static void registerPassNickUser(IntegrationHarness &h, Client &client,
                                 const std::string &nick,
                                 const std::string &user)
{
    const int fd = client.getFd();
    const std::string first = "PASS secret\r\nNICK " + nick + "\r\nUS";
    const std::string second = "ER " + user + " 0 * :" + nick + " User\r\n";

    CHECK(h.consume(fd, first));
    CHECK(h.lastDispatched() == 2);
    CHECK(!client.isRegistered());
    CHECK(h.output.countContaining(fd, " 001 ") == 0);
    CHECK(h.protocol.pendingSize(fd) == 2);

    CHECK(h.consume(fd, second));
    CHECK(h.lastDispatched() == 1);
    CHECK(client.isRegistered());
    CHECK(client.hasWelcomed());
    CHECK(h.output.countContaining(fd, " 001 " + nick + " ") == 1);
    CHECK(h.output.allLinesUseCrlf(fd));
}

static void testProtocolRegistrationAndDispatch()
{
    IntegrationHarness h;
    Client &alice = h.addClient(10);
    Client &bob = h.addClient(11);
    Client &duplicate = h.addClient(12);

    CHECK(h.dispatcher.size() == 15);
    CHECK(h.dispatcher.hasHandler("privmsg"));
    CHECK(h.dispatcher.hasHandler("PING"));

    registerPassUserNick(h, alice);
    registerPassNickUser(h, bob, "Bob", "bob");

    CHECK(h.consume(12, "PASS secret\r\nNICK alice2\r\n"));
    CHECK(duplicate.hasPassOk());
    CHECK(!duplicate.hasNick());
    CHECK(!duplicate.isRegistered());
    CHECK(h.output.contains(12, " 433 "));

    h.output.clear(10);
    CHECK(!h.consume(10, "NOTACOMMAND argument\r\n"));
    CHECK(h.lastDispatched() == 1);
    CHECK(h.output.lines(10).empty());
}

static void testPreRegistrationCommandsUseStarTarget()
{
    IntegrationHarness h;
    Client &pending = h.addClient(13);

    CHECK(h.consume(13,
        "JOIN #too-early\r\nPRIVMSG #too-early :not registered\r\n"));
    CHECK(h.lastDispatched() == 2);
    CHECK(!pending.isRegistered());
    CHECK(h.channels.empty());
    CHECK(h.output.lines(13).size() == 2);
    CHECK(h.output.countContaining(
        13, ":irc.test 451 * :You have not registered\r\n") == 2);
    CHECK(h.output.allLinesUseCrlf(13));
}

static void testChannelsMessagesModesAndQuit()
{
    IntegrationHarness h;
    Client &alice = h.addClient(20);
    Client &bob = h.addClient(21);

    registerPassNickUser(h, alice, "Alice", "alice");
    registerPassNickUser(h, bob, "Bob", "bob");
    h.output.clearAll();

    CHECK(h.consume(20, "JOIN #room\r\n"));
    CHECK(h.channels.size() == 1);
    ChannelMap::iterator roomIt = h.channels.find("#room");
    CHECK(roomIt != h.channels.end());
    if (roomIt == h.channels.end())
        return;

    Channel *room = roomIt->second;
    CHECK(room->hasMember(20));
    CHECK(room->isOperator(20));
    CHECK(alice.isInChannel("#room"));
    CHECK(h.output.contains(20, " JOIN :#room\r\n"));
    CHECK(h.output.contains(20, " 353 Alice = #room :@Alice\r\n"));

    CHECK(h.consume(21, "JOIN #room\r\n"));
    CHECK(room->memberCount() == 2);
    CHECK(room->hasMember(21));
    CHECK(!room->isOperator(21));
    CHECK(bob.isInChannel("#room"));
    CHECK(h.output.contains(20, ":Bob!bob@localhost JOIN :#room\r\n"));

    h.output.clearAll();
    CHECK(h.consume(20, "PRIVMSG #room :hello Bob\r\n"));
    CHECK(h.output.lines(20).empty());
    CHECK(h.output.contains(
        21, ":Alice!alice@localhost PRIVMSG #room :hello Bob\r\n"));

    CHECK(h.consume(21, "PRIVMSG Alice :private hello\r\n"));
    CHECK(h.output.contains(
        20, ":Bob!bob@localhost PRIVMSG Alice :private hello\r\n"));

    h.output.clearAll();
    CHECK(h.consume(21, "MODE #room +i\r\n"));
    CHECK(!room->isInviteOnly());
    CHECK(h.output.contains(21, " 482 Bob #room "));

    h.output.clearAll();
    CHECK(h.consume(20, "MODE #room +itkl secret-key 2\r\n"));
    CHECK(room->isInviteOnly());
    CHECK(room->isTopicLocked());
    CHECK(room->hasKey());
    CHECK(room->getKey() == "secret-key");
    CHECK(room->hasLimit());
    CHECK(room->getLimit() == 2);
    CHECK(h.output.contains(20, " MODE #room +itkl secret-key 2\r\n"));
    CHECK(h.output.contains(21, " MODE #room +itkl secret-key 2\r\n"));

    h.output.clearAll();
    CHECK(h.consume(20, "MODE #room\r\n"));
    CHECK(h.output.contains(
        20, ":irc.test 324 Alice #room +itkl * 2\r\n"));
    CHECK(!h.output.contains(20, "secret-key"));

    CHECK(h.consume(20, "MODE #room +o Bob\r\n"));
    CHECK(room->isOperator(21));
    CHECK(h.consume(21, "MODE #room -i\r\n"));
    CHECK(!room->isInviteOnly());

    CHECK(h.consume(21, "QUIT :gone away\r\n"));
    CHECK(bob.shouldDisconnect());
    CHECK(bob.getQuitReason() == "gone away");
}

static void testChannelOperatorCommands()
{
    IntegrationHarness h;
    Client &alice = h.addClient(30);
    Client &bob = h.addClient(31);
    Client &charlie = h.addClient(32);

    registerPassNickUser(h, alice, "Alice", "alice");
    registerPassNickUser(h, bob, "Bob", "bob");
    registerPassNickUser(h, charlie, "Charlie", "charlie");
    h.output.clearAll();

    CHECK(h.consume(30, "JOIN #staff\r\n"));
    CHECK(h.consume(31, "JOIN #staff\r\n"));
    ChannelMap::iterator staffIt = h.channels.find("#staff");
    CHECK(staffIt != h.channels.end());
    if (staffIt == h.channels.end())
        return;

    Channel *staff = staffIt->second;
    CHECK(staff->isOperator(30));
    CHECK(!staff->isOperator(31));
    CHECK(staff->isTopicLocked());

    h.output.clearAll();
    CHECK(h.consume(31, "TOPIC #staff :not allowed\r\n"));
    CHECK(staff->getTopic().empty());
    CHECK(h.output.contains(
        31, ":irc.test 482 Bob #staff :You're not channel operator\r\n"));
    CHECK(h.output.lines(30).empty());

    h.output.clearAll();
    CHECK(h.consume(31, "INVITE Charlie #staff\r\n"));
    CHECK(!staff->isInvited(32));
    CHECK(h.output.contains(
        31, ":irc.test 482 Bob #staff :You're not channel operator\r\n"));
    CHECK(h.output.lines(32).empty());

    h.output.clearAll();
    CHECK(h.consume(31, "KICK #staff Alice :not allowed\r\n"));
    CHECK(staff->hasMember(30));
    CHECK(staff->hasMember(31));
    CHECK(h.output.contains(
        31, ":irc.test 482 Bob #staff :You're not channel operator\r\n"));

    h.output.clearAll();
    CHECK(h.consume(30, "TOPIC #staff :Correction ready\r\n"));
    CHECK(staff->getTopic() == "Correction ready");
    CHECK(h.output.contains(
        30, ":Alice!alice@localhost TOPIC #staff :Correction ready\r\n"));
    CHECK(h.output.contains(
        31, ":Alice!alice@localhost TOPIC #staff :Correction ready\r\n"));

    h.output.clearAll();
    CHECK(h.consume(31, "TOPIC #staff\r\n"));
    CHECK(h.output.contains(
        31, ":irc.test 332 Bob #staff :Correction ready\r\n"));

    h.output.clearAll();
    CHECK(h.consume(30, "MODE #staff +i\r\n"));
    CHECK(staff->isInviteOnly());
    CHECK(h.consume(32, "JOIN #staff\r\n"));
    CHECK(!staff->hasMember(32));
    CHECK(!charlie.isInChannel("#staff"));
    CHECK(h.output.contains(
        32, ":irc.test 473 Charlie #staff :Cannot join channel (+i)\r\n"));

    h.output.clearAll();
    CHECK(h.consume(30, "INVITE Charlie #staff\r\n"));
    CHECK(staff->isInvited(32));
    CHECK(h.output.contains(
        30, ":irc.test 341 Alice Charlie #staff\r\n"));
    CHECK(h.output.contains(
        32, ":Alice!alice@localhost INVITE Charlie :#staff\r\n"));

    h.output.clearAll();
    CHECK(h.consume(32, "JOIN #staff\r\n"));
    CHECK(staff->hasMember(32));
    CHECK(charlie.isInChannel("#staff"));
    CHECK(!staff->isInvited(32));

    h.output.clearAll();
    CHECK(h.consume(31, "KICK #staff Charlie :not allowed\r\n"));
    CHECK(staff->hasMember(32));
    CHECK(h.output.contains(
        31, ":irc.test 482 Bob #staff :You're not channel operator\r\n"));

    h.output.clearAll();
    CHECK(h.consume(30, "KICK #staff Charlie :review complete\r\n"));
    CHECK(!staff->hasMember(32));
    CHECK(!charlie.isInChannel("#staff"));
    CHECK(h.output.contains(
        32, ":Alice!alice@localhost KICK #staff Charlie :review complete\r\n"));
    CHECK(h.output.contains(
        31, ":Alice!alice@localhost KICK #staff Charlie :review complete\r\n"));

    h.output.clearAll();
    CHECK(h.consume(32, "JOIN #staff\r\n"));
    CHECK(!staff->hasMember(32));
    CHECK(h.output.contains(
        32, ":irc.test 473 Charlie #staff :Cannot join channel (+i)\r\n"));
}

static void testDccPayloadForwarding()
{
    IntegrationHarness h;
    Client &alice = h.addClient(40);
    Client &bob = h.addClient(41);
    const std::string dccSend =
        "\001DCC SEND example.txt 2130706433 5000 12\001";

    registerPassNickUser(h, alice, "Alice", "alice");
    registerPassNickUser(h, bob, "Bob", "bob");
    h.output.clearAll();

    CHECK(h.consume(40, "PRIVMSG Bob :" + dccSend + "\r\n"));
    CHECK(h.output.contains(
        41, ":Alice!alice@localhost PRIVMSG Bob :" + dccSend + "\r\n"));
}

int main()
{
    testProtocolRegistrationAndDispatch();
    testPreRegistrationCommandsUseStarTarget();
    testChannelsMessagesModesAndQuit();
    testChannelOperatorCommands();
    testDccPayloadForwarding();

    if (gFailures != 0)
    {
        std::cerr << gFailures << " of " << gChecks << " checks failed"
                  << std::endl;
        return 1;
    }

    std::cout << "integration_tests: " << gChecks
              << " checks passed" << std::endl;
    return 0;
}
