#include "../inc/irc-protocol.hpp"

IrcProtocolResult::IrcProtocolResult() : oversizedLines(0){}

IrcProtocol::IrcProtocol() : bufferManager(IrcParser::MAX_LINE_LENGTH) {}

IrcProtocolResult IrcProtocol::consume( int clientFd, const char *data, std::size_t length)
{
    IrcProtocolResult protocolResult;
    const IrcBufferFeedResult bufferResult
        = bufferManager.append(clientFd, data, length);

    protocolResult.oversizedLines = bufferResult.oversizedLines;
    for (std::vector<std::string>::const_iterator line = bufferResult.lines.begin();
         line != bufferResult.lines.end(); ++line)
    {
        if (line->empty())
            continue;
        const IrcParseResult parsed = IrcParser::parseLine(*line);

        if (parsed.success)
            protocolResult.messages.push_back(parsed.message);
        else
        {
            IrcInvalidLine invalid;

            invalid.line = *line;
            invalid.error = parsed.error;
            protocolResult.invalidLines.push_back(invalid);
        }
    }
    return protocolResult;
}

void IrcProtocol::removeClient(int clientFd)
{
    bufferManager.removeClient(clientFd);
}

void IrcProtocol::clear()
{
    bufferManager.clear();
}

std::size_t IrcProtocol::pendingSize(int clientFd) const
{
    return bufferManager.pendingSize(clientFd);
}

bool IrcProtocol::isDiscarding(int clientFd) const
{
    return bufferManager.isDiscarding(clientFd);
}
