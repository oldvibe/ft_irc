#ifndef CLIENT_OUTPUT_HPP
#define CLIENT_OUTPUT_HPP

#include <string>

class ClientOutput
{
public:
    virtual ~ClientOutput() {}
    virtual void queueMessage(int fd, const std::string &message) = 0;
};

#endif
