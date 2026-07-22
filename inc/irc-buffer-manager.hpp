#ifndef IRC_BUFFER_MANAGER_HPP
#define IRC_BUFFER_MANAGER_HPP

#include <cstddef>
#include <map>
#include <string>
#include <vector>

struct IrcBufferFeedResult
{
    std::vector<std::string> lines;
    std::size_t oversizedLines;

    IrcBufferFeedResult();
};

class IrcBufferManager
{
public:
    explicit IrcBufferManager(std::size_t maxLineLength = 510);

    IrcBufferFeedResult append(int clientFd, const char *data,
                               std::size_t length);
    void removeClient(int clientFd);
    void clear();
    std::size_t pendingSize(int clientFd) const;
    bool isDiscarding(int clientFd) const;

private:
    struct ClientBuffer
    {
        std::string pending;
        bool discarding;
        bool previousWasCarriageReturn;

        ClientBuffer();
    };

    typedef std::map<int, ClientBuffer> BufferMap;

    BufferMap buffers;
    std::size_t maxLineLength;
};

#endif
