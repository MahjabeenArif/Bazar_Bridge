#ifndef BAZAARBRIDGE_ORDER_H
#define BAZAARBRIDGE_ORDER_H

#include "../dsa/DynamicArray.h"
#include <string>

namespace bb {
namespace models {

struct OrderItem {
    std::string productId;
    std::string sellerId;
    std::string productTitle;
    int quantity;
    double unitPrice;

    OrderItem() : quantity(0), unitPrice(0.0) {}
};

struct Order {
    std::string id;
    std::string buyerId;
    std::string status; // Placed, Confirmed, Packed, Dispatched, Delivered, Cancelled, ReturnRequested, Refunded
    std::string couponCode;
    double subtotal;
    double discountAmount;
    double deliveryFee;
    double total;
    std::string shippingAddress;
    std::string createdAt;
    std::string updatedAt;
    std::string statusHistory; // semicolon-separated trace
    dsa::DynamicArray<OrderItem> items;

    Order()
        : status("Placed"),
          subtotal(0.0),
          discountAmount(0.0),
          deliveryFee(0.0),
          total(0.0) {}

    bool involvesSeller(const std::string& sellerId) const {
        for (int i = 0; i < items.size(); ++i) {
            if (items[i].sellerId == sellerId) return true;
        }
        return false;
    }

    bool containsProduct(const std::string& productId) const {
        for (int i = 0; i < items.size(); ++i) {
            if (items[i].productId == productId) return true;
        }
        return false;
    }
};

} // namespace models
} // namespace bb

#endif // BAZAARBRIDGE_ORDER_H
