#include "network-server.hpp"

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

static void testLegacyAndIntegratedSignatures(void)
{
    typedef void (*SignalSetupFunction)(void);
    typedef void (NetworkServer::*VoidMethod)(void);
    typedef void (NetworkServer::*IntMethod)(int);
    typedef void (NetworkServer::*TwoIntMethod)(int, int);
    typedef void (NetworkServer::*ParseMethod)(char **);
    typedef void (NetworkServer::*SendMethod)(
        int, const std::string &);
    typedef bool (NetworkServer::*ReceiveMethod)(unsigned int &, int);
    typedef void (NetworkServer::*FlushMethod)(unsigned int &, int);
    typedef void (NetworkServer::*LegacyDisconnectMethod)(
        unsigned int &, int);
    typedef void (NetworkServer::*FullDisconnectMethod)(
        unsigned int &, int, const std::string &, bool);
    typedef int (NetworkServer::*PortGetter)(void) const;
    typedef std::string (NetworkServer::*PasswordGetter)(void) const;

    SignalSetupFunction setup = &signal_setup;
    VoidMethod setServerInfos = &NetworkServer::SetServerInfosStruct;
    VoidMethod openServer = &NetworkServer::server_socket;
    VoidMethod pollClients = &NetworkServer::poll_clients;
    VoidMethod checkEvents = &NetworkServer::check_revents;
    VoidMethod acceptClient = &NetworkServer::process_new_client;
    VoidMethod run = &NetworkServer::run;
    IntMethod setStopSignal = &NetworkServer::get_stopsignal;
    IntMethod insertPollFd = &NetworkServer::Poll_Vector_Insert;
    TwoIntMethod printLogs = &NetworkServer::print_logs;
    ParseMethod parseInput = &NetworkServer::parse_input;
    SendMethod sendResponse = &NetworkServer::send_response;
    SendMethod queueMessage = &NetworkServer::queueMessage;
    ReceiveMethod receiveClient = &NetworkServer::process_existing_client;
    FlushMethod flushWrites = &NetworkServer::flush_pending_writes;
    LegacyDisconnectMethod disconnectClient
        = static_cast<LegacyDisconnectMethod>(
            &NetworkServer::disconnected_client);
    FullDisconnectMethod fullDisconnect
        = static_cast<FullDisconnectMethod>(
            &NetworkServer::disconnected_client);
    PortGetter getPort = &NetworkServer::GetPort;
    PasswordGetter getPassword = &NetworkServer::GetPassword;

    CHECK(setup != 0);
    CHECK(setServerInfos != 0);
    CHECK(openServer != 0);
    CHECK(pollClients != 0);
    CHECK(checkEvents != 0);
    CHECK(acceptClient != 0);
    CHECK(run != 0);
    CHECK(setStopSignal != 0);
    CHECK(insertPollFd != 0);
    CHECK(printLogs != 0);
    CHECK(parseInput != 0);
    CHECK(sendResponse != 0);
    CHECK(queueMessage != 0);
    CHECK(receiveClient != 0);
    CHECK(flushWrites != 0);
    CHECK(fullDisconnect != 0);
    CHECK(disconnectClient != 0);
    CHECK(getPort != 0);
    CHECK(getPassword != 0);
}

static void testConstructionAndSafeAdapters(void)
{
    char executable[] = "network_compat_tests";
    char initialPort[] = "4242";
    char initialPassword[] = "secret";
    char *initialArguments[] = {
        executable, initialPort, initialPassword, 0
    };
    NetworkServer server(initialArguments);

    CHECK(server.GetPort() == 4242);
    CHECK(server.GetPassword() == "secret");

    char updatedPort[] = "6697";
    char updatedPassword[] = "updated-secret";
    char *updatedArguments[] = {
        executable, updatedPort, updatedPassword, 0
    };
    server.parse_input(updatedArguments);
    server.SetServerInfosStruct();

    CHECK(server.GetPort() == 6697);
    CHECK(server.GetPassword() == "updated-secret");

    server.get_stopsignal(1);
    CHECK(NetworkServer::stop_signal == 1);
    server.get_stopsignal(0);
    CHECK(NetworkServer::stop_signal == 0);

    // Unknown descriptors are deliberately ignored by both output adapters.
    // These calls exercise the compatibility bridge without socket I/O.
    server.send_response(-1, "ignored");
    ClientOutput &output = server;
    output.queueMessage(-1, "ignored");
    CHECK(NetworkServer::stop_signal == 0);
}

static void testCompatibilityTypesAndConstants(void)
{
    NetworkServer::SocketCreationException socketError;
    NetworkServer::SetSocketOptionError socketOptionError;
    NetworkServer::BindException bindError;
    NetworkServer::ListenException listenError;
    NetworkServer::AcceptException acceptError;
    NetworkServer::PollException pollError;
    NetworkServer::InetNtopException addressError;
    NetworkServer::FullPollException fullPollError;
    NetworkServer::RecvSyscallException receiveError;
    NetworkServer::SendSyscallException sendError;

    CHECK(BACKLOG > 0);
    CHECK(MAX_CLIENTS > 1);
    CHECK(readsize > 0);
    CHECK(socketError.what()[0] != '\0');
    CHECK(socketOptionError.what()[0] != '\0');
    CHECK(bindError.what()[0] != '\0');
    CHECK(listenError.what()[0] != '\0');
    CHECK(acceptError.what()[0] != '\0');
    CHECK(pollError.what()[0] != '\0');
    CHECK(addressError.what()[0] != '\0');
    CHECK(fullPollError.what()[0] != '\0');
    CHECK(receiveError.what()[0] != '\0');
    CHECK(sendError.what()[0] != '\0');
}

int main(void)
{
    testLegacyAndIntegratedSignatures();
    testConstructionAndSafeAdapters();
    testCompatibilityTypesAndConstants();

    if (gFailures != 0)
    {
        std::cerr << gFailures << " of " << gChecks
                  << " compatibility checks failed" << std::endl;
        return 1;
    }
    std::cout << "network_compat_tests: " << gChecks
              << " checks passed" << std::endl;
    return 0;
}
