#include "../inc/irc-buffer-manager.hpp"

#include <stdexcept>

IrcBufferFeedResult::IrcBufferFeedResult() : oversizedLines(0) {}

IrcBufferManager::ClientBuffer::ClientBuffer() : discarding(false), previousWasCarriageReturn(false) {}

IrcBufferManager::IrcBufferManager(std::size_t maximumLineLength) : maxLineLength(maximumLineLength) {}

IrcBufferFeedResult IrcBufferManager::append(int clientFd, const char *data, std::size_t length)
{
    IrcBufferFeedResult result;

    if (data == NULL && length != 0)
        throw std::invalid_argument("IrcBufferManager received a null buffer");
    if (length == 0)
        return result;

    ClientBuffer &client = buffers[clientFd];
    for (std::size_t index = 0; index < length; ++index)
    {
        const char current = data[index];

        if (client.discarding)
        {
            if (client.previousWasCarriageReturn && current == '\n')
            {
                client.discarding = false;
                client.previousWasCarriageReturn = false;
            }
            else
                client.previousWasCarriageReturn = current == '\r';
            continue;
        }

        client.pending.push_back(current);
        if (client.pending.size() >= 2
            && client.pending[client.pending.size() - 2] == '\r'
            && client.pending[client.pending.size() - 1] == '\n')
        {
            const std::size_t lineLength = client.pending.size() - 2;

            if (lineLength <= maxLineLength)
                result.lines.push_back(client.pending.substr(0, lineLength));
            else
                ++result.oversizedLines;
            client.pending.clear();
        }
        else if (client.pending.size() > maxLineLength)
        {
            const bool mayBeDelimiter = client.pending.size() - 1
                == maxLineLength && current == '\r';

            if (!mayBeDelimiter)
            {
                client.discarding = true;
                client.previousWasCarriageReturn = current == '\r';
                client.pending.clear();
                ++result.oversizedLines;
            }
        }
    }
    return result;
}

void IrcBufferManager::removeClient(int clientFd)
{
    buffers.erase(clientFd);
}

void IrcBufferManager::clear()
{
    buffers.clear();
}

std::size_t IrcBufferManager::pendingSize(int clientFd) const
{
    BufferMap::const_iterator client = buffers.find(clientFd);

    if (client == buffers.end())
        return 0;
    return client->second.pending.size();
}

bool IrcBufferManager::isDiscarding(int clientFd) const
{
    BufferMap::const_iterator client = buffers.find(clientFd);

    return client != buffers.end() && client->second.discarding;
}
