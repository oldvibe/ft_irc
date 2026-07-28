#ifndef CHANNEL_HPP
#define CHANNEL_HPP
#include <cstddef>
#include <map>
#include <set>
#include <string>

class Client;

class Channel
{
public:
    explicit Channel(const std::string &name);
    ~Channel();

    // Basic info
    const std::string &getName()  const;
    const std::string &getTopic() const;
    void               setTopic(const std::string &topic);

    // Members
    void    addMember(Client *client);
    void    removeMember(Client *client);
    bool    hasMember(int fd) const;
    bool    hasMember(const std::string &nick) const;
    std::size_t memberCount() const;
    bool    isEmpty()      const;
    const std::map<int, Client *> &getMembers() const;
    Client *getMemberByNick(const std::string &nick) const;

    // Operators
    void    addOperator(int fd);
    void    removeOperator(int fd);
    bool    isOperator(int fd) const;

    // Invite list
    void    addInvited(int fd);
    void    removeInvited(int fd);
    bool    isInvited(int fd) const;

    // Modes
    bool        isInviteOnly()   const;
    bool        isTopicLocked()  const;
    bool        hasKey()         const;
    bool        hasLimit()       const;
    std::string getKey()         const;
    std::size_t getLimit()       const;

    void setInviteOnly(bool v);
    void setTopicLocked(bool v);
    void setKey(const std::string &k);
    void unsetKey();
    void setLimit(std::size_t l);
    void unsetLimit();

    // Build mode string for RPL_MYINFO / MODE queries
    std::string getModeString() const;

    // Broadcast a message to all members, optionally skipping one fd
    void broadcast(const std::string &msg, int skipFd = -1) const;

private:
    std::string             _name;
    std::string             _topic;
    std::map<int, Client *> _members;   // fd → Client*
    std::set<int>           _operators;
    std::set<int>           _invited;

    // Mode flags
    bool        _inviteOnly;
    bool        _topicLocked;
    bool        _hasKey;
    std::string _key;
    bool        _hasLimit;
    std::size_t _limit;
};
#endif
