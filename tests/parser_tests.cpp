#include "command-dispatcher.hpp"
#include "irc-protocol.hpp"

#include <cstddef>
#include <iostream>
#include <string>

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

static IrcProtocolResult feed(IrcProtocol &protocol, int clientFd,
                              const std::string &data)
{
    return protocol.consume(clientFd, data.data(), data.size());
}

static void testLineParser()
{
    IrcParseResult parsed = IrcParser::parseLine("PRIVMSG #1337 :salam labas");

    CHECK(parsed.success);
    CHECK(parsed.message.prefix.empty());
    CHECK(parsed.message.command == "PRIVMSG");
    CHECK(parsed.message.parameters.size() == 2);
    CHECK(parsed.message.parameters[0] == "#1337");
    CHECK(parsed.message.parameters[1] == "salam labas");

    parsed = IrcParser::parseLine(
        "  :nick!user@host   privmsg  #42   :hello :still trailing");
    CHECK(parsed.success);
    CHECK(parsed.message.prefix == "nick!user@host");
    CHECK(parsed.message.command == "PRIVMSG");
    CHECK(parsed.message.parameters.size() == 2);
    CHECK(parsed.message.parameters[1] == "hello :still trailing");

    parsed = IrcParser::parseLine("NOTICE nick :");
    CHECK(parsed.success);
    CHECK(parsed.message.parameters.size() == 2);
    CHECK(parsed.message.parameters[1].empty());

    parsed = IrcParser::parseLine(":server.example 001 nick :welcome");
    CHECK(parsed.success);
    CHECK(parsed.message.command == "001");
}

static void testInvalidLines()
{
    IrcParseResult parsed = IrcParser::parseLine("");

    CHECK(!parsed.success);
    CHECK(parsed.error == IRC_PARSE_EMPTY_LINE);
    parsed = IrcParser::parseLine(":nick");
    CHECK(!parsed.success);
    CHECK(parsed.error == IRC_PARSE_MISSING_COMMAND);
    parsed = IrcParser::parseLine(":bad:prefix NICK neo");
    CHECK(!parsed.success);
    CHECK(parsed.error == IRC_PARSE_INVALID_PREFIX);
    parsed = IrcParser::parseLine("N1CK neo");
    CHECK(!parsed.success);
    CHECK(parsed.error == IRC_PARSE_INVALID_COMMAND);

    std::string nulLine("NICK neo");
    nulLine.push_back('\0');
    parsed = IrcParser::parseLine(nulLine);
    CHECK(!parsed.success);
    CHECK(parsed.error == IRC_PARSE_INVALID_BYTE);

    std::string parameters("CMD");
    for (int index = 0; index < IrcParser::MAX_PARAMETERS; ++index)
        parameters += " p";
    parsed = IrcParser::parseLine(parameters);
    CHECK(parsed.success);
    CHECK(parsed.message.parameters.size() == IrcParser::MAX_PARAMETERS);
    parsed = IrcParser::parseLine(parameters + " extra");
    CHECK(!parsed.success);
    CHECK(parsed.error == IRC_PARSE_TOO_MANY_PARAMETERS);
}

static void testEmptyProtocolLineIsIgnored()
{
    IrcProtocol protocol;
    const IrcProtocolResult result = feed(protocol, 5, "\r\nNICK neo\r\n\r\n");

    CHECK(result.messages.size() == 1);
    CHECK(result.messages[0].command == "NICK");
    CHECK(result.invalidLines.empty());
}

static void testFragmentationAndPipelining()
{
    IrcProtocol protocol;
    IrcProtocolResult result = feed(protocol, 10, "PRIVMSG #13");

    CHECK(result.messages.empty());
    CHECK(protocol.pendingSize(10) == 11);
    result = feed(protocol, 10, "37 :salam\r");
    CHECK(result.messages.empty());
    result = feed(protocol, 10, "\nNICK neo\r\nUSER neo 0 * :Neo User\r\nJO");
    CHECK(result.messages.size() == 3);
    CHECK(result.messages[0].command == "PRIVMSG");
    CHECK(result.messages[0].parameters[1] == "salam");
    CHECK(result.messages[1].command == "NICK");
    CHECK(result.messages[2].parameters[3] == "Neo User");
    CHECK(protocol.pendingSize(10) == 2);
    result = feed(protocol, 10, "IN #1337\r\n");
    CHECK(result.messages.size() == 1);
    CHECK(result.messages[0].command == "JOIN");
    CHECK(result.messages[0].parameters[0] == "#1337");
    CHECK(protocol.pendingSize(10) == 0);
}

static void testIndependentClientBuffers()
{
    IrcProtocol protocol;

    CHECK(feed(protocol, 20, "NICK al").messages.empty());
    CHECK(feed(protocol, 21, "NICK bob\r\n").messages.size() == 1);
    IrcProtocolResult result = feed(protocol, 20, "ice\r\n");
    CHECK(result.messages.size() == 1);
    CHECK(result.messages[0].parameters[0] == "alice");

    CHECK(feed(protocol, 20, "PING token\n").messages.empty());
    CHECK(protocol.pendingSize(20) == 11);
    protocol.removeClient(20);
    CHECK(protocol.pendingSize(20) == 0);
}

static void testOneByteAtATime()
{
    IrcProtocol protocol;
    const std::string wire("PRIVMSG #tiny :one byte at a time\r\n");
    std::size_t messageCount = 0;
    IrcMessage completed;

    for (std::string::size_type index = 0; index < wire.size(); ++index)
    {
        const IrcProtocolResult result
            = protocol.consume(22, wire.data() + index, 1);

        if (index + 1 < wire.size())
            CHECK(result.messages.empty());
        messageCount += result.messages.size();
        if (!result.messages.empty())
            completed = result.messages[0];
    }
    CHECK(messageCount == 1);
    CHECK(completed.command == "PRIVMSG");
    CHECK(completed.parameters.size() == 2);
    CHECK(completed.parameters[1] == "one byte at a time");
}

static void testOversizedLineRecovery()
{
    IrcProtocol protocol;
    const std::string maximum(IrcParser::MAX_LINE_LENGTH, 'A');
    IrcProtocolResult result = feed(protocol, 30, maximum + "\r\n");

    CHECK(result.oversizedLines == 0);
    CHECK(result.messages.size() == 1);
    CHECK(result.messages[0].command.size() == IrcParser::MAX_LINE_LENGTH);

    const std::string oversized(IrcParser::MAX_LINE_LENGTH + 1, 'B');
    result = feed(protocol, 30, oversized + "\r\nNICK recovered\r\n");
    CHECK(result.oversizedLines == 1);
    CHECK(result.messages.size() == 1);
    CHECK(result.messages[0].command == "NICK");
    CHECK(result.messages[0].parameters[0] == "recovered");
    CHECK(!protocol.isDiscarding(30));
}

struct FakeClient
{
    int fd;
};

class FakeServer
{
public:
    FakeServer() : calls(0), lastClient(-1)
    {
    }

    void join(FakeClient &client, const IrcMessage &message)
    {
        ++calls;
        lastClient = client.fd;
        lastMessage = message;
    }

    void privmsg(FakeClient &client, const IrcMessage &message)
    {
        ++calls;
        lastClient = client.fd;
        lastMessage = message;
    }

    int calls;
    int lastClient;
    IrcMessage lastMessage;
};

static void testDispatcher()
{
    CommandDispatcher<FakeServer, FakeClient> dispatcher;
    FakeServer server;
    FakeClient client;
    IrcMessage message;

    client.fd = 42;
    CHECK(dispatcher.bind("join", &FakeServer::join));
    CHECK(dispatcher.bind("PRIVMSG", &FakeServer::privmsg));
    CHECK(!dispatcher.bind("JOIN", &FakeServer::join));
    CHECK(dispatcher.size() == 2);
    CHECK(dispatcher.hasHandler("JoIn"));

    message.command = "jOiN";
    message.parameters.push_back("#1337");
    CHECK(dispatcher.dispatch(server, client, message));
    CHECK(server.calls == 1);
    CHECK(server.lastClient == 42);
    CHECK(server.lastMessage.parameters[0] == "#1337");

    message.command = "UNKNOWN";
    CHECK(!dispatcher.dispatch(server, client, message));
    CHECK(server.calls == 1);
    CHECK(dispatcher.unbind("JOIN"));
    CHECK(!dispatcher.hasHandler("join"));
}

int main()
{
    testLineParser();
    testInvalidLines();
    testEmptyProtocolLineIsIgnored();
    testFragmentationAndPipelining();
    testIndependentClientBuffers();
    testOneByteAtATime();
    testOversizedLineRecovery();
    testDispatcher();

    if (gFailures != 0)
    {
        std::cerr << gFailures << " of " << gChecks << " checks failed"
                  << std::endl;
        return 1;
    }
    std::cout << "All " << gChecks << " parser checks passed" << std::endl;
    return 0;
}
