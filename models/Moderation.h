#ifndef BAZAARBRIDGE_MODERATION_H
#define BAZAARBRIDGE_MODERATION_H

#include <string>

namespace bb {
namespace models {

struct Coupon {
    std::string code;
    std::string description;
    double discountPercent;
    double minOrderAmount;
    bool freeShipping;
    bool active;

    Coupon() : discountPercent(0.0), minOrderAmount(0.0), freeShipping(false), active(true) {}
};

struct Report {
    std::string id;
    std::string reporterId;
    std::string targetType; // "product", "chat", "return", "complaint"
    std::string targetId;
    std::string reason;
    std::string status;     // "Pending", "Resolved", "Dismissed"
    std::string resolutionNote;
    std::string createdAt;
};

struct AuditLog {
    std::string id;
    std::string adminId;
    std::string action;
    std::string targetId;
    std::string detail;
    std::string timestamp;
};

} // namespace models
} // namespace bb

#endif // BAZAARBRIDGE_MODERATION_H
