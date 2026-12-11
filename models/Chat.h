#ifndef BAZAARBRIDGE_CHAT_H
#define BAZAARBRIDGE_CHAT_H

#include "../dsa/SinglyLinkedList.h"
#include <string>

namespace bb {
namespace models {

struct Message {
    std::string id;
    std::string conversationId;
    std::string senderId;
    std::string senderName;
    std::string text;
    std::string timestamp;
};

/**
 * Private buyer-seller conversation storing messages in a custom
 * SinglyLinkedList for O(1) append and chronological traversal.
 */
struct Conversation {
    std::string id;
    std::string buyerId;
    std::string sellerId;
    std::string productId;
    bool reported;
    bool blocked;
    dsa::SinglyLinkedList<Message> messages;

    Conversation() : reported(false), blocked(false) {}

    bool isParticipant(const std::string& userId) const {
        return userId == buyerId || userId == sellerId;
    }
};

} // namespace models
} // namespace bb

#endif // BAZAARBRIDGE_CHAT_H
