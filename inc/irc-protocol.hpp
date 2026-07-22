#ifndef IRC_PROTOCOL_HPP
#define IRC_PROTOCOL_HPP

#include "irc-buffer-manager.hpp"
#include "irc-parser.hpp"

#include <cstddef>
#include <string>
#include <vector>

struct IrcInvalidLine
{
    std::string line;
    IrcParseError error;
};

struct IrcProtocolResult
{
    std::vector<IrcMessage> messages;
    std::vector<IrcInvalidLine> invalidLines;
    std::size_t oversizedLines;

    IrcProtocolResult();
};

class IrcProtocol
{
public:
    IrcProtocol();

    IrcProtocolResult consume(int clientFd, const char *data,
                              std::size_t length);
    void removeClient(int clientFd);
    void clear();
    std::size_t pendingSize(int clientFd) const;
    bool isDiscarding(int clientFd) const;

private:
    IrcBufferManager bufferManager;
};

#endif
