#ifndef BAZAARBRIDGE_PRODUCT_H
#define BAZAARBRIDGE_PRODUCT_H

#include <string>

namespace bb {
namespace models {

struct Product {
    std::string id;
    std::string sellerId;
    std::string shopId;
    std::string categoryId;
    std::string title;
    std::string description;
    std::string condition; // e.g., New, Refurbished
    double price;
    double discountPercent;
    int stock;
    double avgRating;
    int reviewCount;
    int popularity;
    bool active;
    bool featured;

    Product()
        : condition("New"),
          price(0.0),
          discountPercent(0.0),
          stock(0),
          avgRating(0.0),
          reviewCount(0),
          popularity(0),
          active(true),
          featured(false) {}

    double effectivePrice() const {
        if (discountPercent <= 0.0) return price;
        double factor = 1.0 - (discountPercent / 100.0);
        if (factor < 0.0) factor = 0.0;
        return price * factor;
    }
};

} // namespace models
} // namespace bb

#endif // BAZAARBRIDGE_PRODUCT_H
