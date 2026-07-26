#pragma once
#include <string>
#include <vector>

class Channel;

class Client
{
public:
    explicit Client(int fd);
    ~Client();

    int getFd() const;
    std::string getNick() const;
    std::string getUser() const;
    std::string getRealname() const;
    std::string getPrefix() const;
    std::string getBuffer() const;
    bool hasPassOk() const;
    bool hasNick() const;
    bool hasUser() const;
    bool isRegistered() const;
    bool isOperator() const;
    bool shouldDisconnect() const;

    void setNick(const std::string &nick);
    void setUser(const std::string &user);
    void setRealname(const std::string &realname);
    void setHostname(const std::string &hostname);
    void setPassOk(bool ok);
    void setOperator(bool op);
    void markForDisconnect();

    void appendToBuffer(const std::string &data);
    void clearBuffer();
    bool hasCompleteLine() const;
    std::string extractLine();

    void sendMsg(const std::string &msg) const;

    void joinChannel(Channel *ch);
    void leaveChannel(Channel *ch);
    bool isInChannel(const std::string &name) const;
    const std::vector<Channel *> &getChannels() const;

private:
    int _fd;
    std::string _nick;
    std::string _user;
    std::string _realname;
    std::string _hostname;
    std::string _recvBuf;
    bool _passOk;
    bool _hasNick;
    bool _hasUser;
    bool _isOperator;
    bool _shouldDisconnect;

    std::vector<Channel *> _channels;
};
