#ifndef CLIENT_HPP
#define CLIENT_HPP
#include "ClientOutput.hpp"
#include <string>
#include <vector>

class Channel;

class Client
{
public:
    explicit Client(int fd, ClientOutput *output = NULL);
    ~Client();

    // Getters
    int         getFd()       const;
    std::string getNick()     const;
    std::string getUser()     const;
    std::string getRealname() const;
    std::string getPrefix()   const; // "nick!user@host"
    bool        hasPassOk()   const;
    bool        hasNick()     const;
    bool        hasUser()     const;
    bool        isRegistered()const;
    bool        isOperator()  const;
    bool        hasWelcomed() const;
    bool        shouldDisconnect() const;
    const std::string &getQuitReason() const;

    // Setters
    void setNick(const std::string &nick);
    void setUser(const std::string &user);
    void setRealname(const std::string &realname);
    void setHostname(const std::string &hostname);
    void setPassOk(bool ok);
    void setOperator(bool op);

    void markWelcomed();
    void requestDisconnect(const std::string &reason);

    // Send a fully-formatted IRC message (ends with \r\n)
    void        sendMsg(const std::string &msg) const;

    // Channel membership (managed by command handlers)
    void        joinChannel(Channel *ch);
    void        leaveChannel(Channel *ch);
    bool        isInChannel(const std::string &name) const;
    const std::vector<Channel *> &getChannels() const;

private:
    int          _fd;
    std::string  _nick;
    std::string  _user;
    std::string  _realname;
    std::string  _hostname;
    bool         _passOk;
    bool         _hasNick;
    bool         _hasUser;
    bool         _isOperator; // server operator (OPER), not channel op
    bool         _welcomed;
    bool         _disconnectRequested;
    std::string  _quitReason;
    ClientOutput *_output;

    std::vector<Channel *> _channels;
};
#endif
