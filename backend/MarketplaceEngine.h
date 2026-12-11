#ifndef BAZAARBRIDGE_MARKETPLACE_ENGINE_H
#define BAZAARBRIDGE_MARKETPLACE_ENGINE_H

#include "../dsa/CategoryTree.h"
#include "../dsa/CircularLinkedList.h"
#include "../dsa/DsaMetrics.h"
#include "../dsa/DynamicArray.h"
#include "../dsa/HashTable.h"
#include "../dsa/ProductGraph.h"
#include "../dsa/Queues.h"
#include "../dsa/Stacks.h"
#include "FileStorage.h"
#include <string>

namespace bb {
namespace backend {

struct ApiResult {
    bool ok;
    int statusCode;
    std::string message;
    std::string dataJson;

    static ApiResult success(const std::string& msg, const std::string& json = "{}") {
        return ApiResult{true, 200, msg, json};
    }

    static ApiResult error(int code, const std::string& msg) {
        return ApiResult{false, code, msg, "{}"};
    }
};

struct PricingSummary {
    double subtotal;
    double discountAmount;
    double deliveryFee;
    double total;
    bool couponApplied;
    std::string couponNote;
};

/**
 * Core BazaarBridge backend engine orchestrating OOP models, custom DSA
 * structures, business policies, and text-file persistence.
 */
class MarketplaceEngine {
private:
    FileStorage storage_;
    PersistedState state_;

    // Custom HashTable indexes rebuilt on load (O(1) average lookup)
    dsa::HashTable<int> userIndexById_;
    dsa::HashTable<int> userIndexByEmail_;
    dsa::HashTable<int> shopIndexById_;
    dsa::HashTable<int> shopIndexBySellerId_;
    dsa::HashTable<int> productIndexById_;
    dsa::HashTable<int> couponIndexByCode_;
    dsa::HashTable<int> orderIndexById_;
    dsa::HashTable<int> convIndexById_;
    dsa::HashTable<int> cartIndexByBuyerId_;
    dsa::HashTable<std::string> sessionUserByToken_;

    // Custom DSA structures powering marketplace features
    dsa::CategoryTree categoryTree_;
    dsa::CircularLinkedList<std::string> featuredRotation_;
    dsa::AdjacencyGraph productGraph_;
    dsa::AdjacencyGraph orderStateGraph_;
    dsa::CircularArrayQueue<std::string> pendingOrderQueue_;
    dsa::LinkedQueue<std::string> notificationQueue_;
    dsa::ArrayStack<std::string> navBackStack_;

    // Recent DSA telemetry (capped ring-like DynamicArray)
    dsa::DynamicArray<dsa::DsaMetric> metrics_;
    int idCounter_;

    void rebuildIndexesAndStructures();
    void initOrderStateGraph();
    void recordMetric(const dsa::DsaMetric& m);
    std::string nextId(const std::string& prefix);

    models::User* findUserById(const std::string& id, int* stepsOut = nullptr) const;
    models::User* findUserByEmail(const std::string& email, int* stepsOut = nullptr) const;
    models::Product* findProductById(const std::string& id, int* stepsOut = nullptr);
    const models::Product* findProductByIdConst(const std::string& id, int* stepsOut = nullptr) const;
    models::Shop* findShopById(const std::string& id);
    models::Order* findOrderById(const std::string& id, int* stepsOut = nullptr);
    models::Cart* getOrCreateCart(const std::string& buyerId);

    void recalculateProductRating(const std::string& productId);
    void appendAuditLog(const std::string& adminId,
                        const std::string& action,
                        const std::string& targetId,
                        const std::string& detail);

    std::string productToJson(const models::Product& p) const;
    std::string orderToJson(const models::Order& o) const;
    std::string userToJson(const models::User* u) const;
    std::string conversationToJson(const models::Conversation* c) const;

public:
    explicit MarketplaceEngine(const std::string& dataDir);

    bool initialize(bool seedIfMissing = true);
    bool reloadFromDisk();

    // Auth & Session
    ApiResult registerUser(const std::string& name,
                           const std::string& email,
                           const std::string& password,
                           const std::string& role,
                           const std::string& recoveryHint,
                           const std::string& recoveryAnswer,
                           const std::string& shopName = "");
    ApiResult login(const std::string& email, const std::string& password);
    ApiResult recoverPassword(const std::string& email,
                              const std::string& recoveryAnswer,
                              const std::string& newPassword);
    ApiResult logout(const std::string& token);
    models::User* authenticate(const std::string& token) const;
    ApiResult getCurrentUser(const std::string& token) const;

    // Catalogue, Search, Sort, Categories, Graph & Featured Rotation
    ApiResult getCategories();
    ApiResult getCatalogue(const std::string& query,
                           const std::string& searchMode,
                           const std::string& categoryId,
                           const std::string& sortBy,
                           const std::string& sortOrder,
                           const std::string& sortAlgo,
                           bool includeInactive = false);
    ApiResult getProductDetails(const std::string& productId,
                                const std::string& token,
                                const std::string& graphAlgo = "bfs");
    ApiResult rotateFeaturedProduct();
    ApiResult getRecentlyViewed(const std::string& token);

    // Seller Storefront & Inventory
    ApiResult getSellerDashboard(const std::string& token);
    ApiResult updateShopProfile(const std::string& token,
                                const std::string& name,
                                const std::string& description,
                                const std::string& location);
    ApiResult createProduct(const std::string& token,
                            const std::string& categoryId,
                            const std::string& title,
                            const std::string& description,
                            const std::string& condition,
                            double price,
                            double discountPercent,
                            int stock,
                            bool featured);
    ApiResult updateProduct(const std::string& token,
                            const std::string& productId,
                            const std::string& title,
                            const std::string& description,
                            double price,
                            double discountPercent,
                            int stock,
                            bool active);

    // Cart, Stack Undo, Pricing & Checkout
    PricingSummary computePricing(const models::Cart& cart, const std::string& couponCode) const;
    ApiResult getCart(const std::string& token, const std::string& couponCode = "");
    ApiResult addToCart(const std::string& token, const std::string& productId, int deltaQty);
    ApiResult setCartQuantity(const std::string& token, const std::string& productId, int newQty);
    ApiResult undoCartAction(const std::string& token);
    ApiResult checkout(const std::string& token,
                       const std::string& shippingAddress,
                       const std::string& couponCode);

    // Orders, FIFO Queue & Graph State Machine
    ApiResult getOrders(const std::string& token);
    ApiResult processNextOrderInQueue(const std::string& token);
    ApiResult updateOrderStatus(const std::string& token,
                                const std::string& orderId,
                                const std::string& nextStatus);
    ApiResult requestOrderReturn(const std::string& token,
                                 const std::string& orderId,
                                 const std::string& reason);

    // Reviews & Offers
    ApiResult submitReview(const std::string& token,
                           const std::string& orderId,
                           const std::string& productId,
                           int rating,
                           const std::string& comment);
    ApiResult spinLuckyDraw(const std::string& token);
    ApiResult getCoupons() const;

    // Private Buyer-Seller Chat
    ApiResult startConversation(const std::string& token,
                                const std::string& productId,
                                const std::string& initialMessage);
    ApiResult getConversations(const std::string& token);
    ApiResult sendMessage(const std::string& token,
                          const std::string& conversationId,
                          const std::string& text);
    ApiResult reportConversation(const std::string& token,
                                 const std::string& conversationId,
                                 const std::string& reason);

    // Admin Moderation, Policies & Audit Log
    ApiResult submitReport(const std::string& token,
                           const std::string& targetType,
                           const std::string& targetId,
                           const std::string& reason);
    ApiResult getAdminDashboard(const std::string& token);
    ApiResult resolveReport(const std::string& token,
                            const std::string& reportId,
                            const std::string& decision,
                            const std::string& note);
    ApiResult toggleUserActive(const std::string& token, const std::string& targetUserId);

    // DSA Inspector & Metrics
    ApiResult getDsaSnapshot(const std::string& token, const std::string& sampleProductId = "PRD-101");
    const dsa::DynamicArray<dsa::DsaMetric>& recentMetrics() const { return metrics_; }
    const PersistedState& state() const { return state_; }
};

} // namespace backend
} // namespace bb

#endif // BAZAARBRIDGE_MARKETPLACE_ENGINE_H
