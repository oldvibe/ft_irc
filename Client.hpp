#pragma once
#include <string>
#include <vector>

class Channel;

class Client
{
public:
    explicit Client(int fd);
    ~Client();

    // Getters
    int         getFd()       const;
    std::string getNick()     const;
    std::string getUser()     const;
    std::string getRealname() const;
    std::string getPrefix()   const; // "nick!user@host"
    std::string getBuffer()   const;
    bool        hasPassOk()   const;
    bool        hasNick()     const;
    bool        hasUser()     const;
    bool        isRegistered()const;
    bool        isOperator()  const;

    // Setters
    void setNick(const std::string &nick);
    void setUser(const std::string &user);
    void setRealname(const std::string &realname);
    void setHostname(const std::string &hostname);
    void setPassOk(bool ok);
    void setOperator(bool op);

    // Buffer management (used by Person 2's parser)
    void        appendToBuffer(const std::string &data);
    void        clearBuffer();
    bool        hasCompleteLine() const;
    std::string extractLine();     // extracts up to first \r\n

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
    std::string  _recvBuf;
    bool         _passOk;
    bool         _hasNick;
    bool         _hasUser;
    bool         _isOperator; // server operator (OPER), not channel op

    std::vector<Channel *> _channels;
};
