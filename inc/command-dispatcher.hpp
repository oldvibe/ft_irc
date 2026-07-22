#ifndef COMMAND_DISPATCHER_HPP
#define COMMAND_DISPATCHER_HPP

#include "irc-message.hpp"

#include <cstddef>
#include <map>
#include <string>

template <typename Receiver, typename Client>
class CommandDispatcher
{
public:
    typedef void (Receiver::*Handler)(Client &, const IrcMessage &);

    bool bind(const std::string &command, Handler handler)
    {
        const std::string normalized = normalize(command);

        if (normalized.empty() || handler == 0)
            return false;
        return handlers.insert(std::make_pair(normalized, handler)).second;
    }

    bool unbind(const std::string &command)
    {
        return handlers.erase(normalize(command)) != 0;
    }

    bool hasHandler(const std::string &command) const
    {
        return handlers.find(normalize(command)) != handlers.end();
    }

    bool dispatch(Receiver &receiver, Client &client,
                  const IrcMessage &message) const
    {
        typename HandlerMap::const_iterator handler;

        handler = handlers.find(normalize(message.command));
        if (handler == handlers.end())
            return false;
        (receiver.*(handler->second))(client, message);
        return true;
    }

    std::size_t size() const
    {
        return handlers.size();
    }

    void clear()
    {
        handlers.clear();
    }

private:
    typedef std::map<std::string, Handler> HandlerMap;

    HandlerMap handlers;

    static std::string normalize(const std::string &command)
    {
        std::string result(command);

        for (std::string::size_type index = 0; index < result.size(); ++index)
        {
            if (result[index] >= 'a' && result[index] <= 'z')
                result[index] = static_cast<char>(result[index] - 'a' + 'A');
        }
        return result;
    }
};

#endif
