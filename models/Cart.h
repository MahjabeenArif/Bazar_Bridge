#ifndef BAZAARBRIDGE_CART_H
#define BAZAARBRIDGE_CART_H

#include "../dsa/DynamicArray.h"
#include "../dsa/Stacks.h"
#include <string>

namespace bb {
namespace models {

struct CartItem {
    std::string productId;
    int quantity;

    CartItem() : quantity(0) {}
    CartItem(const std::string& pid, int qty) : productId(pid), quantity(qty) {}
};

struct CartAction {
    std::string actionType; // "ADD", "UPDATE", "REMOVE"
    std::string productId;
    int previousQty;
    int newQty;

    CartAction() : previousQty(0), newQty(0) {}
    CartAction(const std::string& type, const std::string& pid, int prevQ, int newQ)
        : actionType(type), productId(pid), previousQty(prevQ), newQty(newQ) {}
};

/**
 * Buyer Cart backed by custom DynamicArray for items plus both
 * ArrayStack and LinkedStack for LIFO undo history.
 */
class Cart {
public:
    std::string buyerId;
    dsa::DynamicArray<CartItem> items;
    dsa::ArrayStack<CartAction> undoStack;
    dsa::LinkedStack<CartAction> undoAuditStack;

    int findIndex(const std::string& productId, int* stepsOut = nullptr) const {
        int steps = 0;
        for (int i = 0; i < items.size(); ++i) {
            ++steps;
            if (items[i].productId == productId) {
                if (stepsOut) *stepsOut = steps;
                return i;
            }
        }
        if (stepsOut) *stepsOut = steps;
        return -1;
    }

    int getQuantity(const std::string& productId) const {
        int idx = findIndex(productId);
        return idx >= 0 ? items[idx].quantity : 0;
    }

    void setQuantityRaw(const std::string& productId, int qty) {
        int idx = findIndex(productId);
        if (qty <= 0) {
            if (idx >= 0) items.removeAt(idx);
            return;
        }
        if (idx >= 0) {
            items[idx].quantity = qty;
        } else {
            items.pushBack(CartItem(productId, qty));
        }
    }
};

} // namespace models
} // namespace bb

#endif // BAZAARBRIDGE_CART_H
