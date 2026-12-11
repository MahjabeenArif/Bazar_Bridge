#ifndef BAZAARBRIDGE_REVIEW_H
#define BAZAARBRIDGE_REVIEW_H

#include <string>

namespace bb {
namespace models {

struct Review {
    std::string id;
    std::string productId;
    std::string orderId;
    std::string buyerId;
    std::string buyerName;
    int rating; // 1..5
    std::string comment;
    std::string createdAt;

    Review() : rating(5) {}
};

} // namespace models
} // namespace bb

#endif // BAZAARBRIDGE_REVIEW_H
