#ifndef REPIELS_HPP
#define REPIELS_HPP
#include <string>

// All replies return a ready-to-send string (without \r\n — Client::sendMsg adds it).
// Format: ":server CODE target :message"

namespace Reply
{
    // Helper — builds the ":server CODE nick " prefix
    std::string make(const std::string &server,
                     const std::string &code,
                     const std::string &nick,
                     const std::string &body);

    /* ── Connection registration ───────────────────────────────────── */
    std::string welcome        (const std::string &server, const std::string &nick, const std::string &prefix);
    std::string yourHost       (const std::string &server, const std::string &nick);
    std::string created        (const std::string &server, const std::string &nick);
    std::string myInfo         (const std::string &server, const std::string &nick);

    /* ── Channel info ──────────────────────────────────────────────── */
    std::string noTopic        (const std::string &server, const std::string &nick, const std::string &chan);
    std::string topic          (const std::string &server, const std::string &nick, const std::string &chan, const std::string &topic);
    std::string namReply       (const std::string &server, const std::string &nick, const std::string &chan, const std::string &names);
    std::string endOfNames     (const std::string &server, const std::string &nick, const std::string &chan);
    std::string inviting       (const std::string &server, const std::string &nick, const std::string &invited, const std::string &chan);

    /* ── Errors ────────────────────────────────────────────────────── */
    std::string noSuchNick         (const std::string &server, const std::string &nick, const std::string &target);
    std::string noSuchChannel      (const std::string &server, const std::string &nick, const std::string &chan);
    std::string cannotSendToChan   (const std::string &server, const std::string &nick, const std::string &chan);
    std::string tooManyChannels    (const std::string &server, const std::string &nick, const std::string &chan);
    std::string noRecipient        (const std::string &server, const std::string &nick);
    std::string noTextToSend       (const std::string &server, const std::string &nick);
    std::string noOrigin           (const std::string &server, const std::string &nick);
    std::string unknownCommand     (const std::string &server, const std::string &nick, const std::string &cmd);
    std::string noMotd             (const std::string &server, const std::string &nick);
    std::string noNicknameGiven    (const std::string &server, const std::string &nick);
    std::string erroneousNickname  (const std::string &server, const std::string &nick, const std::string &attempted);
    std::string nicknameInUse      (const std::string &server, const std::string &nick, const std::string &attempted);
    std::string notOnChannel       (const std::string &server, const std::string &nick, const std::string &chan);
    std::string userOnChannel      (const std::string &server, const std::string &nick, const std::string &target, const std::string &chan);
    std::string notRegistered      (const std::string &server, const std::string &nick);
    std::string needMoreParams     (const std::string &server, const std::string &nick, const std::string &cmd);
    std::string alreadyRegistered  (const std::string &server, const std::string &nick);
    std::string passwdMismatch     (const std::string &server, const std::string &nick);
    std::string channelIsFull      (const std::string &server, const std::string &nick, const std::string &chan);
    std::string inviteOnlyChan     (const std::string &server, const std::string &nick, const std::string &chan);
    std::string badChannelKey      (const std::string &server, const std::string &nick, const std::string &chan);
    std::string chanOpPrivsNeeded  (const std::string &server, const std::string &nick, const std::string &chan);
    std::string userNotInChannel   (const std::string &server, const std::string &nick, const std::string &target, const std::string &chan);
    std::string unknownMode        (const std::string &server, const std::string &nick, char modeChar);
}
#endif
