#ifndef BAZAARBRIDGE_SHOP_H
#define BAZAARBRIDGE_SHOP_H

#include <string>

namespace bb {
namespace models {

struct Shop {
    std::string id;
    std::string sellerId;
    std::string name;
    std::string description;
    std::string location;
    double rating;
    bool active;

    Shop() : rating(5.0), active(true) {}
};

} // namespace models
} // namespace bb

#endif // BAZAARBRIDGE_SHOP_H
