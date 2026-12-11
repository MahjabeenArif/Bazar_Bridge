#ifndef BAZAARBRIDGE_FILE_STORAGE_H
#define BAZAARBRIDGE_FILE_STORAGE_H

#include "../dsa/CategoryTree.h"
#include "../dsa/DynamicArray.h"
#include "../dsa/ProductGraph.h"
#include "../models/Cart.h"
#include "../models/Chat.h"
#include "../models/Moderation.h"
#include "../models/Order.h"
#include "../models/Product.h"
#include "../models/Review.h"
#include "../models/Shop.h"
#include "../models/User.h"
#include <string>

namespace bb {
namespace backend {

struct CategoryRecord {
    std::string id;
    std::string name;
    std::string parentId;
};

struct GraphEdgeRecord {
    std::string fromId;
    std::string toId;
    std::string relation;
};

struct PersistedState {
    dsa::DynamicArray<models::User*> users;
    dsa::DynamicArray<models::Shop> shops;
    dsa::DynamicArray<CategoryRecord> categories;
    dsa::DynamicArray<models::Product> products;
    dsa::DynamicArray<models::Coupon> coupons;
    dsa::DynamicArray<models::Order> orders;
    dsa::DynamicArray<models::Review> reviews;
    dsa::DynamicArray<models::Conversation*> conversations;
    dsa::DynamicArray<models::Report> reports;
    dsa::DynamicArray<models::AuditLog> auditLogs;
    dsa::DynamicArray<models::Cart*> carts;
    dsa::DynamicArray<GraphEdgeRecord> graphEdges;

    ~PersistedState() {
        clearOwned();
    }

    void clearOwned() {
        for (int i = 0; i < users.size(); ++i) delete users[i];
        users.clear();
        for (int i = 0; i < conversations.size(); ++i) delete conversations[i];
        conversations.clear();
        for (int i = 0; i < carts.size(); ++i) delete carts[i];
        carts.clear();
    }
};

/**
 * Handles reading/writing all BazaarBridge application records to plain-text
 * files inside the configured data directory.
 */
class FileStorage {
private:
    std::string dataDir_;

    std::string pathFor(const std::string& filename) const;
    bool fileExists(const std::string& path) const;

public:
    explicit FileStorage(const std::string& dataDir);

    bool hasExistingDataset() const;
    void seedDefaultData(PersistedState& state) const;

    bool loadAll(PersistedState& state, int* recordsReadOut = nullptr) const;
    bool saveAll(const PersistedState& state, int* recordsWrittenOut = nullptr) const;

    bool saveUsers(const dsa::DynamicArray<models::User*>& users) const;
    bool saveShops(const dsa::DynamicArray<models::Shop>& shops) const;
    bool saveCategories(const dsa::DynamicArray<CategoryRecord>& categories) const;
    bool saveProducts(const dsa::DynamicArray<models::Product>& products) const;
    bool saveCoupons(const dsa::DynamicArray<models::Coupon>& coupons) const;
    bool saveOrders(const dsa::DynamicArray<models::Order>& orders) const;
    bool saveReviews(const dsa::DynamicArray<models::Review>& reviews) const;
    bool saveConversations(const dsa::DynamicArray<models::Conversation*>& conversations) const;
    bool saveReports(const dsa::DynamicArray<models::Report>& reports) const;
    bool saveAuditLogs(const dsa::DynamicArray<models::AuditLog>& logs) const;
    bool saveCarts(const dsa::DynamicArray<models::Cart*>& carts) const;
    bool saveGraphEdges(const dsa::DynamicArray<GraphEdgeRecord>& edges) const;
};

} // namespace backend
} // namespace bb

#endif // BAZAARBRIDGE_FILE_STORAGE_H
