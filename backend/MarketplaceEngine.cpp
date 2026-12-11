#include "MarketplaceEngine.h"
#include "JsonUtil.h"
#include "SecurityUtil.h"
#include "../dsa/SearchingAlgorithms.h"
#include "../dsa/SortingAlgorithms.h"
#include <cstdlib>
#include <sstream>

namespace bb {
namespace backend {

MarketplaceEngine::MarketplaceEngine(const std::string& dataDir)
    : storage_(dataDir),
      userIndexById_(61),
      userIndexByEmail_(61),
      shopIndexById_(31),
      shopIndexBySellerId_(31),
      productIndexById_(127),
      couponIndexByCode_(31),
      orderIndexById_(127),
      convIndexById_(61),
      cartIndexByBuyerId_(61),
      sessionUserByToken_(61),
      idCounter_(5000) {
    initOrderStateGraph();
}

void MarketplaceEngine::initOrderStateGraph() {
    orderStateGraph_.clear();
    orderStateGraph_.addDirectedEdge("Placed", "Confirmed", "seller-confirm");
    orderStateGraph_.addDirectedEdge("Confirmed", "Packed", "seller-pack");
    orderStateGraph_.addDirectedEdge("Packed", "Dispatched", "seller-dispatch");
    orderStateGraph_.addDirectedEdge("Dispatched", "Delivered", "carrier-deliver");

    // Separate valid branches for cancellation and return/refund
    orderStateGraph_.addDirectedEdge("Placed", "Cancelled", "buyer-or-seller-cancel");
    orderStateGraph_.addDirectedEdge("Confirmed", "Cancelled", "buyer-or-seller-cancel");
    orderStateGraph_.addDirectedEdge("Delivered", "ReturnRequested", "buyer-return-request");
    orderStateGraph_.addDirectedEdge("ReturnRequested", "Refunded", "admin-or-seller-refund");
}

void MarketplaceEngine::recordMetric(const dsa::DsaMetric& m) {
    if (metrics_.size() >= 30) {
        metrics_.removeAt(0);
    }
    metrics_.pushBack(m);
}

std::string MarketplaceEngine::nextId(const std::string& prefix) {
    ++idCounter_;
    std::ostringstream oss;
    oss << prefix << "-" << idCounter_;
    return oss.str();
}

bool MarketplaceEngine::initialize(bool seedIfMissing) {
    if (!storage_.hasExistingDataset() && seedIfMissing) {
        storage_.seedDefaultData(state_);
        storage_.saveAll(state_);
    } else {
        int recordsRead = 0;
        storage_.loadAll(state_, &recordsRead);
        recordMetric(dsa::DsaMetric("File Handling", "Sequential File Scan", "loadAll",
                                    recordsRead, recordsRead, "O(n)",
                                    "Loaded persisted records from /data/*.txt"));
    }
    rebuildIndexesAndStructures();
    return true;
}

bool MarketplaceEngine::reloadFromDisk() {
    int recordsRead = 0;
    storage_.loadAll(state_, &recordsRead);
    rebuildIndexesAndStructures();
    recordMetric(dsa::DsaMetric("File Handling", "Sequential File Scan", "reloadFromDisk",
                                recordsRead, recordsRead, "O(n)",
                                "Reloaded state from disk and rebuilt all DSA indexes"));
    return true;
}

void MarketplaceEngine::rebuildIndexesAndStructures() {
    userIndexById_.clear();
    userIndexByEmail_.clear();
    shopIndexById_.clear();
    shopIndexBySellerId_.clear();
    productIndexById_.clear();
    couponIndexByCode_.clear();
    orderIndexById_.clear();
    convIndexById_.clear();
    cartIndexByBuyerId_.clear();
    categoryTree_.clear();
    featuredRotation_.clear();
    productGraph_.clear();
    pendingOrderQueue_.clear();

    for (int i = 0; i < state_.users.size(); ++i) {
        userIndexById_.put(state_.users[i]->id(), i);
        userIndexByEmail_.put(dsa::toLowerCopy(state_.users[i]->email()), i);
    }

    for (int i = 0; i < state_.shops.size(); ++i) {
        shopIndexById_.put(state_.shops[i].id, i);
        shopIndexBySellerId_.put(state_.shops[i].sellerId, i);
    }

    for (int i = 0; i < state_.categories.size(); ++i) {
        const auto& c = state_.categories[i];
        categoryTree_.addCategory(c.id, c.name, c.parentId);
    }
    categoryTree_.resetCounts();

    for (int i = 0; i < state_.products.size(); ++i) {
        const auto& p = state_.products[i];
        productIndexById_.put(p.id, i);
        productGraph_.addVertex(p.id);
        if (p.active) {
            categoryTree_.incrementDirectCount(p.categoryId);
            if (p.featured) {
                featuredRotation_.append(p.id);
            }
        }
    }

    for (int i = 0; i < state_.graphEdges.size(); ++i) {
        const auto& e = state_.graphEdges[i];
        productGraph_.addUndirectedEdge(e.fromId, e.toId, e.relation);
    }

    for (int i = 0; i < state_.coupons.size(); ++i) {
        couponIndexByCode_.put(dsa::toLowerCopy(state_.coupons[i].code), i);
    }

    for (int i = 0; i < state_.orders.size(); ++i) {
        orderIndexById_.put(state_.orders[i].id, i);
        if (state_.orders[i].status == "Placed") {
            pendingOrderQueue_.enqueue(state_.orders[i].id);
        }
    }

    for (int i = 0; i < state_.conversations.size(); ++i) {
        convIndexById_.put(state_.conversations[i]->id, i);
    }

    for (int i = 0; i < state_.carts.size(); ++i) {
        cartIndexByBuyerId_.put(state_.carts[i]->buyerId, i);
    }

    idCounter_ = 5000 + state_.users.size() + state_.products.size() + state_.orders.size() +
                 state_.reviews.size() + state_.conversations.size() + state_.reports.size() +
                 state_.auditLogs.size() + 100;
}

models::User* MarketplaceEngine::findUserById(const std::string& id, int* stepsOut) const {
    int* idx = userIndexById_.find(id, stepsOut);
    return idx ? state_.users[*idx] : nullptr;
}

models::User* MarketplaceEngine::findUserByEmail(const std::string& email, int* stepsOut) const {
    int* idx = userIndexByEmail_.find(dsa::toLowerCopy(trimWhitespace(email)), stepsOut);
    return idx ? state_.users[*idx] : nullptr;
}

models::Product* MarketplaceEngine::findProductById(const std::string& id, int* stepsOut) {
    int* idx = productIndexById_.find(id, stepsOut);
    return idx ? &state_.products[*idx] : nullptr;
}

const models::Product* MarketplaceEngine::findProductByIdConst(const std::string& id, int* stepsOut) const {
    int* idx = productIndexById_.find(id, stepsOut);
    return idx ? &state_.products[*idx] : nullptr;
}

models::Shop* MarketplaceEngine::findShopById(const std::string& id) {
    int* idx = shopIndexById_.find(id);
    return idx ? &state_.shops[*idx] : nullptr;
}

models::Order* MarketplaceEngine::findOrderById(const std::string& id, int* stepsOut) {
    int* idx = orderIndexById_.find(id, stepsOut);
    return idx ? &state_.orders[*idx] : nullptr;
}

models::Cart* MarketplaceEngine::getOrCreateCart(const std::string& buyerId) {
    int* idx = cartIndexByBuyerId_.find(buyerId);
    if (idx) return state_.carts[*idx];
    auto* cart = new models::Cart();
    cart->buyerId = buyerId;
    int newIdx = state_.carts.size();
    state_.carts.pushBack(cart);
    cartIndexByBuyerId_.put(buyerId, newIdx);
    return cart;
}

void MarketplaceEngine::recalculateProductRating(const std::string& productId) {
    models::Product* p = findProductById(productId);
    if (!p) return;
    int count = 0;
    double sum = 0.0;
    for (int i = 0; i < state_.reviews.size(); ++i) {
        if (state_.reviews[i].productId == productId) {
            sum += state_.reviews[i].rating;
            ++count;
        }
    }
    p->reviewCount = count;
    p->avgRating = count > 0 ? (sum / count) : 0.0;
}

void MarketplaceEngine::appendAuditLog(const std::string& adminId,
                                       const std::string& action,
                                       const std::string& targetId,
                                       const std::string& detail) {
    models::AuditLog log;
    log.id = nextId("AUD");
    log.adminId = adminId;
    log.action = action;
    log.targetId = targetId;
    log.detail = detail;
    log.timestamp = nowTimestamp();
    state_.auditLogs.pushBack(log);
    storage_.saveAuditLogs(state_.auditLogs);
}

std::string MarketplaceEngine::userToJson(const models::User* u) const {
    if (!u) return "null";
    std::ostringstream oss;
    oss << "{"
        << "\"id\":" << jsonStr(u->id()) << ","
        << "\"name\":" << jsonStr(u->name()) << ","
        << "\"email\":" << jsonStr(u->email()) << ","
        << "\"role\":" << jsonStr(u->roleLabel()) << ","
        << "\"active\":" << (u->isActive() ? "true" : "false") << ","
        << "\"createdAt\":" << jsonStr(u->createdAt());
    if (u->role() == models::UserRole::Buyer) {
        const auto* b = static_cast<const models::Buyer*>(u);
        oss << ",\"rewardPoints\":" << b->rewardPoints();
    } else if (u->role() == models::UserRole::Seller) {
        const auto* s = static_cast<const models::Seller*>(u);
        oss << ",\"shopId\":" << jsonStr(s->shopId())
            << ",\"verified\":" << (s->isVerified() ? "true" : "false");
    }
    oss << "}";
    return oss.str();
}

std::string MarketplaceEngine::productToJson(const models::Product& p) const {
    int dummy = 0;
    const models::User* seller = findUserById(p.sellerId, &dummy);
    int* sIdx = shopIndexById_.find(p.shopId);
    std::string shopName = sIdx ? state_.shops[*sIdx].name : "Bazaar Shop";
    dsa::CategoryNode* cat = categoryTree_.find(p.categoryId);
    std::string catName = cat ? cat->name : p.categoryId;

    std::ostringstream oss;
    oss << "{"
        << "\"id\":" << jsonStr(p.id) << ","
        << "\"sellerId\":" << jsonStr(p.sellerId) << ","
        << "\"sellerName\":" << jsonStr(seller ? seller->name() : "Seller") << ","
        << "\"shopId\":" << jsonStr(p.shopId) << ","
        << "\"shopName\":" << jsonStr(shopName) << ","
        << "\"categoryId\":" << jsonStr(p.categoryId) << ","
        << "\"categoryName\":" << jsonStr(catName) << ","
        << "\"title\":" << jsonStr(p.title) << ","
        << "\"description\":" << jsonStr(p.description) << ","
        << "\"condition\":" << jsonStr(p.condition) << ","
        << "\"price\":" << jsonNum(p.price) << ","
        << "\"discountPercent\":" << jsonNum(p.discountPercent) << ","
        << "\"effectivePrice\":" << jsonNum(p.effectivePrice()) << ","
        << "\"stock\":" << p.stock << ","
        << "\"avgRating\":" << jsonNum(p.avgRating) << ","
        << "\"reviewCount\":" << p.reviewCount << ","
        << "\"popularity\":" << p.popularity << ","
        << "\"active\":" << (p.active ? "true" : "false") << ","
        << "\"featured\":" << (p.featured ? "true" : "false")
        << "}";
    return oss.str();
}

std::string MarketplaceEngine::orderToJson(const models::Order& o) const {
    const models::User* buyer = findUserById(o.buyerId);
    std::ostringstream oss;
    oss << "{"
        << "\"id\":" << jsonStr(o.id) << ","
        << "\"buyerId\":" << jsonStr(o.buyerId) << ","
        << "\"buyerName\":" << jsonStr(buyer ? buyer->name() : o.buyerId) << ","
        << "\"status\":" << jsonStr(o.status) << ","
        << "\"couponCode\":" << jsonStr(o.couponCode) << ","
        << "\"subtotal\":" << jsonNum(o.subtotal) << ","
        << "\"discountAmount\":" << jsonNum(o.discountAmount) << ","
        << "\"deliveryFee\":" << jsonNum(o.deliveryFee) << ","
        << "\"total\":" << jsonNum(o.total) << ","
        << "\"shippingAddress\":" << jsonStr(o.shippingAddress) << ","
        << "\"createdAt\":" << jsonStr(o.createdAt) << ","
        << "\"updatedAt\":" << jsonStr(o.updatedAt) << ","
        << "\"statusHistory\":" << jsonStr(o.statusHistory) << ","
        << "\"validNextStatuses\":[";
    auto nexts = orderStateGraph_.neighborsOf(o.status);
    for (int i = 0; i < nexts.size(); ++i) {
        if (i > 0) oss << ",";
        oss << jsonStr(nexts[i]);
    }
    oss << "],\"items\":[";
    for (int i = 0; i < o.items.size(); ++i) {
        if (i > 0) oss << ",";
        const auto& it = o.items[i];
        bool alreadyReviewed = false;
        for (int r = 0; r < state_.reviews.size(); ++r) {
            if (state_.reviews[r].orderId == o.id && state_.reviews[r].productId == it.productId) {
                alreadyReviewed = true;
                break;
            }
        }
        oss << "{"
            << "\"productId\":" << jsonStr(it.productId) << ","
            << "\"sellerId\":" << jsonStr(it.sellerId) << ","
            << "\"productTitle\":" << jsonStr(it.productTitle) << ","
            << "\"quantity\":" << it.quantity << ","
            << "\"unitPrice\":" << jsonNum(it.unitPrice) << ","
            << "\"reviewed\":" << (alreadyReviewed ? "true" : "false")
            << "}";
    }
    oss << "]}";
    return oss.str();
}

std::string MarketplaceEngine::conversationToJson(const models::Conversation* c) const {
    const models::User* buyer = findUserById(c->buyerId);
    const models::User* seller = findUserById(c->sellerId);
    const models::Product* prod = findProductByIdConst(c->productId);

    std::ostringstream oss;
    oss << "{"
        << "\"id\":" << jsonStr(c->id) << ","
        << "\"buyerId\":" << jsonStr(c->buyerId) << ","
        << "\"buyerName\":" << jsonStr(buyer ? buyer->name() : c->buyerId) << ","
        << "\"sellerId\":" << jsonStr(c->sellerId) << ","
        << "\"sellerName\":" << jsonStr(seller ? seller->name() : c->sellerId) << ","
        << "\"productId\":" << jsonStr(c->productId) << ","
        << "\"productTitle\":" << jsonStr(prod ? prod->title : c->productId) << ","
        << "\"reported\":" << (c->reported ? "true" : "false") << ","
        << "\"blocked\":" << (c->blocked ? "true" : "false") << ","
        << "\"messageCount\":" << c->messages.size() << ","
        << "\"messages\":[";
    int idx = 0;
    c->messages.traverse([&](const models::Message& m) {
        if (idx++ > 0) oss << ",";
        oss << "{"
            << "\"id\":" << jsonStr(m.id) << ","
            << "\"senderId\":" << jsonStr(m.senderId) << ","
            << "\"senderName\":" << jsonStr(m.senderName) << ","
            << "\"text\":" << jsonStr(m.text) << ","
            << "\"timestamp\":" << jsonStr(m.timestamp)
            << "}";
    });
    oss << "]}";
    return oss.str();
}

// ======================= Auth & Session =======================

ApiResult MarketplaceEngine::registerUser(const std::string& name,
                                          const std::string& email,
                                          const std::string& password,
                                          const std::string& role,
                                          const std::string& recoveryHint,
                                          const std::string& recoveryAnswer,
                                          const std::string& shopName) {
    std::string cleanName = trimWhitespace(name);
    std::string cleanEmail = dsa::toLowerCopy(trimWhitespace(email));
    if (cleanName.empty() || cleanEmail.empty() || password.size() < 4) {
        return ApiResult::error(400, "Name, valid email, and password (min 4 chars) are required.");
    }
    if (findUserByEmail(cleanEmail) != nullptr) {
        return ApiResult::error(409, "An account with this email already exists.");
    }
    if (role == "admin") {
        return ApiResult::error(403, "Admin accounts cannot be self-registered.");
    }

    std::string uid = nextId(role == "seller" ? "USR-S" : "USR-B");
    std::string ts = nowTimestamp();
    std::string pwHash = hashSecret(password);
    std::string hint = recoveryHint.empty() ? "Favorite city?" : recoveryHint;
    std::string ansHash = hashSecret(dsa::toLowerCopy(trimWhitespace(recoveryAnswer.empty() ? "giki" : recoveryAnswer)));

    models::User* newUser = nullptr;
    if (role == "seller") {
        std::string shId = nextId("SHP");
        auto* s = new models::Seller(uid, cleanName, cleanEmail, pwHash, hint, ansHash, true, ts, shId, true);
        newUser = s;
        models::Shop shop;
        shop.id = shId;
        shop.sellerId = uid;
        shop.name = trimWhitespace(shopName).empty() ? (cleanName + "'s Store") : trimWhitespace(shopName);
        shop.description = "New verified BazaarBridge seller storefront.";
        shop.location = "Pakistan";
        shop.rating = 5.0;
        shop.active = true;
        int shIdx = state_.shops.size();
        state_.shops.pushBack(shop);
        shopIndexById_.put(shop.id, shIdx);
        shopIndexBySellerId_.put(uid, shIdx);
        storage_.saveShops(state_.shops);
    } else {
        newUser = new models::Buyer(uid, cleanName, cleanEmail, pwHash, hint, ansHash, true, ts, 50);
    }

    int uIdx = state_.users.size();
    state_.users.pushBack(newUser);
    userIndexById_.put(uid, uIdx);
    userIndexByEmail_.put(cleanEmail, uIdx);
    storage_.saveUsers(state_.users);

    std::string token = hashSecret(uid + "_" + ts, "SESSION_SALT");
    sessionUserByToken_.put(token, uid);

    recordMetric(dsa::DsaMetric("HashTable", "Separate Chaining Insert", "registerUser",
                                userIndexByEmail_.size(), 1, "O(1) avg",
                                "Indexed new account email & ID in HashTable and saved users.txt"));

    std::ostringstream oss;
    oss << "{\"token\":" << jsonStr(token) << ",\"user\":" << userToJson(newUser) << "}";
    return ApiResult::success("Account created successfully.", oss.str());
}

ApiResult MarketplaceEngine::login(const std::string& email, const std::string& password) {
    int steps = 0;
    models::User* user = findUserByEmail(email, &steps);
    recordMetric(dsa::DsaMetric("HashTable", "DJB2 Hash Lookup", "login",
                                userIndexByEmail_.size(), steps, "O(1) avg",
                                "Looked up user record by email in HashTable"));

    if (!user || user->passwordHash() != hashSecret(password)) {
        return ApiResult::error(401, "Invalid email or password.");
    }
    if (!user->isActive()) {
        return ApiResult::error(403, "This account has been suspended by an administrator.");
    }

    std::string token = hashSecret(user->id() + "_" + nowTimestamp() + "_" + std::to_string(idCounter_++), "SESSION");
    sessionUserByToken_.put(token, user->id());

    std::ostringstream oss;
    oss << "{\"token\":" << jsonStr(token) << ",\"user\":" << userToJson(user) << "}";
    return ApiResult::success("Signed in successfully.", oss.str());
}

ApiResult MarketplaceEngine::recoverPassword(const std::string& email,
                                             const std::string& recoveryAnswer,
                                             const std::string& newPassword) {
    if (newPassword.size() < 4) {
        return ApiResult::error(400, "New password must be at least 4 characters.");
    }
    int steps = 0;
    models::User* user = findUserByEmail(email, &steps);
    if (!user) {
        return ApiResult::error(404, "No account found with that email.");
    }
    std::string ansHash = hashSecret(dsa::toLowerCopy(trimWhitespace(recoveryAnswer)));
    if (ansHash != user->recoveryAnswerHash()) {
        return ApiResult::error(403, "Recovery answer did not match. Hint: " + user->recoveryHint());
    }
    user->setPasswordHash(hashSecret(newPassword));
    storage_.saveUsers(state_.users);
    return ApiResult::success("Password reset successfully. You may now sign in.");
}

ApiResult MarketplaceEngine::logout(const std::string& token) {
    sessionUserByToken_.remove(token);
    return ApiResult::success("Logged out.");
}

models::User* MarketplaceEngine::authenticate(const std::string& token) const {
    if (token.empty()) return nullptr;
    std::string* uid = sessionUserByToken_.find(token);
    if (!uid) return nullptr;
    models::User* u = findUserById(*uid);
    if (!u || !u->isActive()) return nullptr;
    return u;
}

ApiResult MarketplaceEngine::getCurrentUser(const std::string& token) const {
    models::User* u = authenticate(token);
    if (!u) return ApiResult::error(401, "Not authenticated.");
    return ApiResult::success("Authenticated", "{\"user\":" + userToJson(u) + "}");
}

// ======================= Catalogue & Discovery =======================

ApiResult MarketplaceEngine::getCategories() {
    int steps = 0;
    auto list = categoryTree_.traversePreOrder(&steps);
    recordMetric(dsa::DsaMetric("CategoryTree", "Recursive Pre-Order Traversal", "getCategories",
                                list.size(), steps, "O(n)",
                                "Recursively traversed category hierarchy and aggregated product counts"));

    std::ostringstream oss;
    oss << "{\"categories\":[";
    for (int i = 0; i < list.size(); ++i) {
        if (i > 0) oss << ",";
        oss << "{"
            << "\"id\":" << jsonStr(list[i].id) << ","
            << "\"name\":" << jsonStr(list[i].name) << ","
            << "\"parentId\":" << jsonStr(list[i].parentId) << ","
            << "\"depth\":" << list[i].depth << ","
            << "\"directProductCount\":" << list[i].directProductCount << ","
            << "\"recursiveProductCount\":" << list[i].recursiveProductCount
            << "}";
    }
    oss << "]}";
    return ApiResult::success("Categories loaded.", oss.str());
}

ApiResult MarketplaceEngine::getCatalogue(const std::string& query,
                                          const std::string& searchMode,
                                          const std::string& categoryId,
                                          const std::string& sortBy,
                                          const std::string& sortOrder,
                                          const std::string& sortAlgo,
                                          bool includeInactive) {
    // 1. Category subtree filter via recursive CategoryTree
    dsa::DynamicArray<std::string> allowedCats;
    bool filterByCat = !categoryId.empty() && categoryId != "CAT-ROOT";
    if (filterByCat) {
        int catSteps = 0;
        allowedCats = categoryTree_.getSubtreeCategoryIds(categoryId, &catSteps);
        recordMetric(dsa::DsaMetric("CategoryTree", "Recursive Subtree Collect", "filterCategory",
                                    state_.categories.size() + 1, catSteps, "O(n)",
                                    "Collected subtree category IDs under " + categoryId));
    }

    auto matchesCategory = [&](const models::Product& p) -> bool {
        if (!includeInactive && !p.active) return false;
        if (!filterByCat) return true;
        for (int i = 0; i < allowedCats.size(); ++i) {
            if (allowedCats[i] == p.categoryId) return true;
        }
        return false;
    };

    dsa::DynamicArray<models::Product> results;
    std::string cleanQuery = trimWhitespace(query);

    // 2. Search step (HashTable O(1), Binary Search O(log n), or Linear Search O(n))
    if (!cleanQuery.empty()) {
        std::string mode = searchMode.empty() ? "auto" : searchMode;
        if (mode == "auto" && cleanQuery.rfind("PRD-", 0) == 0) {
            mode = "hash";
        }

        if (mode == "hash") {
            int steps = 0;
            int bucket = 0;
            int* idxPtr = productIndexById_.find(cleanQuery, &steps, &bucket);
            if (idxPtr) {
                const auto& prod = state_.products[*idxPtr];
                if (matchesCategory(prod)) results.pushBack(prod);
            }
            recordMetric(dsa::DsaMetric("HashTable", "Hash Lookup by Product ID", "searchProduct",
                                        state_.products.size(), steps, "O(1) avg",
                                        "Key '" + cleanQuery + "' mapped to bucket " + std::to_string(bucket)));
        } else if (mode == "binary") {
            dsa::DynamicArray<models::Product> pool;
            for (int i = 0; i < state_.products.size(); ++i) {
                if (matchesCategory(state_.products[i])) pool.pushBack(state_.products[i]);
            }
            dsa::mergeSort(pool, [](const models::Product& a, const models::Product& b) {
                return dsa::toLowerCopy(a.title) < dsa::toLowerCopy(b.title);
            });
            int steps = 0;
            auto idxs = dsa::binarySearchPrefix(pool, cleanQuery, [](const models::Product& p) {
                return p.title;
            }, &steps);
            for (int i = 0; i < idxs.size(); ++i) {
                results.pushBack(pool[idxs[i]]);
            }
            recordMetric(dsa::DsaMetric("DynamicArray", "Binary Search (Prefix)", "searchProduct",
                                        pool.size(), steps, "O(log n)",
                                        "Sorted title keys and ran binary search for '" + cleanQuery + "'"));
        } else {
            int steps = 0;
            std::string qLow = dsa::toLowerCopy(cleanQuery);
            auto idxs = dsa::linearSearchAll(state_.products, [&](const models::Product& p) {
                if (!matchesCategory(p)) return false;
                return dsa::toLowerCopy(p.title).find(qLow) != std::string::npos ||
                       dsa::toLowerCopy(p.description).find(qLow) != std::string::npos ||
                       dsa::toLowerCopy(p.id).find(qLow) != std::string::npos;
            }, &steps);
            for (int i = 0; i < idxs.size(); ++i) {
                results.pushBack(state_.products[idxs[i]]);
            }
            recordMetric(dsa::DsaMetric("DynamicArray", "Linear Search", "searchProduct",
                                        state_.products.size(), steps, "O(n)",
                                        "Scanned product records for '" + cleanQuery + "'"));
        }
    } else {
        for (int i = 0; i < state_.products.size(); ++i) {
            if (matchesCategory(state_.products[i])) results.pushBack(state_.products[i]);
        }
    }

    // 3. Sorting step (Bubble / Insertion / Merge Sort)
    std::string field = sortBy.empty() ? "popularity" : sortBy;
    bool desc = (sortOrder != "asc");
    std::string algo = sortAlgo.empty() ? "merge" : sortAlgo;

    auto comparator = [&](const models::Product& a, const models::Product& b) -> bool {
        if (field == "price") {
            return desc ? (a.effectivePrice() > b.effectivePrice()) : (a.effectivePrice() < b.effectivePrice());
        } else if (field == "rating") {
            return desc ? (a.avgRating > b.avgRating) : (a.avgRating < b.avgRating);
        } else if (field == "title") {
            std::string al = dsa::toLowerCopy(a.title);
            std::string bl = dsa::toLowerCopy(b.title);
            return desc ? (al > bl) : (al < bl);
        }
        return desc ? (a.popularity > b.popularity) : (a.popularity < b.popularity);
    };

    dsa::SortStats sStats;
    std::string algoName = "Merge Sort";
    std::string tc = "O(n log n)";
    if (algo == "bubble") {
        sStats = dsa::bubbleSort(results, comparator);
        algoName = "Bubble Sort";
        tc = "O(n^2)";
    } else if (algo == "insertion") {
        sStats = dsa::insertionSort(results, comparator);
        algoName = "Insertion Sort";
        tc = "O(n^2)";
    } else {
        sStats = dsa::mergeSort(results, comparator);
    }

    recordMetric(dsa::DsaMetric("DynamicArray", algoName, "sortCatalogue",
                                results.size(), sStats.comparisons, tc,
                                "Sorted by " + field + " (" + (desc ? "desc" : "asc") +
                                "), swaps/moves=" + std::to_string(sStats.swapsOrMoves)));

    std::ostringstream oss;
    oss << "{\"count\":" << results.size() << ",\"products\":[";
    for (int i = 0; i < results.size(); ++i) {
        if (i > 0) oss << ",";
        oss << productToJson(results[i]);
    }
    oss << "]}";
    return ApiResult::success("Catalogue loaded.", oss.str());
}

ApiResult MarketplaceEngine::getProductDetails(const std::string& productId,
                                               const std::string& token,
                                               const std::string& graphAlgo) {
    int hashSteps = 0;
    models::Product* p = findProductById(productId, &hashSteps);
    if (!p) return ApiResult::error(404, "Product not found.");

    recordMetric(dsa::DsaMetric("HashTable", "O(1) Product Lookup", "viewProduct",
                                state_.products.size(), hashSteps, "O(1) avg",
                                "Fetched product " + productId + " via HashTable"));

    // Update buyer's DoublyLinkedList recently viewed history if signed in as buyer
    models::User* u = authenticate(token);
    if (u && u->role() == models::UserRole::Buyer) {
        auto* b = static_cast<models::Buyer*>(u);
        int dllSteps = 0;
        b->recordViewedProduct(productId, &dllSteps);
        storage_.saveUsers(state_.users);
        recordMetric(dsa::DsaMetric("DoublyLinkedList", "Push Unique Front (LRU)", "recordRecentlyViewed",
                                    b->recentlyViewed().size(), dllSteps + 1, "O(1) node move / O(n) dedup",
                                    "Updated recently viewed products for " + b->name()));
    }

    // Related products via Graph BFS or DFS
    int graphSteps = 0;
    bool useDfs = (graphAlgo == "dfs");
    auto relatedIds = useDfs
        ? productGraph_.dfs(productId, 4, &graphSteps)
        : productGraph_.bfs(productId, 4, &graphSteps);

    recordMetric(dsa::DsaMetric("AdjacencyGraph", useDfs ? "Depth-First Search (DFS)" : "Breadth-First Search (BFS)",
                                "relatedProducts", productGraph_.vertexCount(), graphSteps, "O(V + E)",
                                "Traversed product relationship graph from " + productId));

    std::ostringstream oss;
    oss << "{\"product\":" << productToJson(*p) << ",\"reviews\":[";
    int rIdx = 0;
    for (int i = 0; i < state_.reviews.size(); ++i) {
        if (state_.reviews[i].productId == productId) {
            if (rIdx++ > 0) oss << ",";
            const auto& r = state_.reviews[i];
            oss << "{"
                << "\"id\":" << jsonStr(r.id) << ","
                << "\"buyerName\":" << jsonStr(r.buyerName) << ","
                << "\"rating\":" << r.rating << ","
                << "\"comment\":" << jsonStr(r.comment) << ","
                << "\"createdAt\":" << jsonStr(r.createdAt)
                << "}";
        }
    }
    oss << "],\"relatedProducts\":[";
    int relCount = 0;
    for (int i = 0; i < relatedIds.size(); ++i) {
        const models::Product* rp = findProductByIdConst(relatedIds[i]);
        if (rp && rp->active) {
            if (relCount++ > 0) oss << ",";
            oss << productToJson(*rp);
        }
    }
    oss << "]}";
    return ApiResult::success("Product details loaded.", oss.str());
}

ApiResult MarketplaceEngine::rotateFeaturedProduct() {
    if (featuredRotation_.empty()) {
        return ApiResult::success("No featured products.", "{\"featured\":null,\"rotation\":[]}");
    }
    std::string pid = featuredRotation_.currentAndAdvance();
    const models::Product* p = findProductByIdConst(pid);
    recordMetric(dsa::DsaMetric("CircularLinkedList", "Cursor Advance (Next)", "rotateFeatured",
                                featuredRotation_.size(), 1, "O(1)",
                                "Rotated featured banner cursor to " + pid));

    std::ostringstream oss;
    oss << "{\"featured\":" << (p ? productToJson(*p) : "null") << ",\"rotation\":[";
    int idx = 0;
    featuredRotation_.traverseAll([&](const std::string& id) {
        if (idx++ > 0) oss << ",";
        oss << jsonStr(id);
    });
    oss << "]}";
    return ApiResult::success("Featured promotion rotated.", oss.str());
}

ApiResult MarketplaceEngine::getRecentlyViewed(const std::string& token) {
    models::User* u = authenticate(token);
    if (!u || u->role() != models::UserRole::Buyer) {
        return ApiResult::success("Guest view", "{\"products\":[]}");
    }
    auto* b = static_cast<models::Buyer*>(u);
    std::ostringstream oss;
    oss << "{\"products\":[";
    int count = 0;
    b->recentlyViewed().traverseForward([&](const std::string& pid) {
        const models::Product* p = findProductByIdConst(pid);
        if (p && p->active) {
            if (count++ > 0) oss << ",";
            oss << productToJson(*p);
        }
    });
    oss << "]}";
    return ApiResult::success("Recently viewed loaded.", oss.str());
}

// ======================= Seller Storefront =======================

ApiResult MarketplaceEngine::getSellerDashboard(const std::string& token) {
    models::User* u = authenticate(token);
    if (!u || u->role() != models::UserRole::Seller) {
        return ApiResult::error(403, "Seller authentication required.");
    }
    auto* seller = static_cast<models::Seller*>(u);
    models::Shop* shop = findShopById(seller->shopId());

    std::ostringstream oss;
    oss << "{\"shop\":";
    if (shop) {
        oss << "{"
            << "\"id\":" << jsonStr(shop->id) << ","
            << "\"name\":" << jsonStr(shop->name) << ","
            << "\"description\":" << jsonStr(shop->description) << ","
            << "\"location\":" << jsonStr(shop->location) << ","
            << "\"rating\":" << jsonNum(shop->rating)
            << "}";
    } else {
        oss << "null";
    }

    oss << ",\"products\":[";
    int pCount = 0;
    for (int i = 0; i < state_.products.size(); ++i) {
        if (state_.products[i].sellerId == seller->id()) {
            if (pCount++ > 0) oss << ",";
            oss << productToJson(state_.products[i]);
        }
    }
    oss << "],\"orders\":[";
    int oCount = 0;
    for (int i = 0; i < state_.orders.size(); ++i) {
        if (state_.orders[i].involvesSeller(seller->id())) {
            if (oCount++ > 0) oss << ",";
            oss << orderToJson(state_.orders[i]);
        }
    }
    oss << "],\"pendingQueueSize\":" << pendingOrderQueue_.size() << "}";
    return ApiResult::success("Seller dashboard loaded.", oss.str());
}

ApiResult MarketplaceEngine::updateShopProfile(const std::string& token,
                                               const std::string& name,
                                               const std::string& description,
                                               const std::string& location) {
    models::User* u = authenticate(token);
    if (!u || u->role() != models::UserRole::Seller) {
        return ApiResult::error(403, "Seller authentication required.");
    }
    auto* seller = static_cast<models::Seller*>(u);
    models::Shop* shop = findShopById(seller->shopId());
    if (!shop) return ApiResult::error(404, "Shop not found.");
    if (!trimWhitespace(name).empty()) shop->name = trimWhitespace(name);
    if (!trimWhitespace(description).empty()) shop->description = trimWhitespace(description);
    if (!trimWhitespace(location).empty()) shop->location = trimWhitespace(location);
    storage_.saveShops(state_.shops);
    return ApiResult::success("Shop profile updated.");
}

ApiResult MarketplaceEngine::createProduct(const std::string& token,
                                           const std::string& categoryId,
                                           const std::string& title,
                                           const std::string& description,
                                           const std::string& condition,
                                           double price,
                                           double discountPercent,
                                           int stock,
                                           bool featured) {
    models::User* u = authenticate(token);
    if (!u || u->role() != models::UserRole::Seller) {
        return ApiResult::error(403, "Only sellers can create product listings.");
    }
    if (trimWhitespace(title).empty() || price <= 0.0 || stock < 0) {
        return ApiResult::error(400, "Valid product title, positive price, and non-negative stock required.");
    }
    auto* seller = static_cast<models::Seller*>(u);

    models::Product p;
    p.id = nextId("PRD");
    p.sellerId = seller->id();
    p.shopId = seller->shopId();
    p.categoryId = categoryTree_.find(categoryId) ? categoryId : "CAT-ELEC";
    p.title = trimWhitespace(title);
    p.description = trimWhitespace(description).empty() ? "Quality product listed on BazaarBridge." : trimWhitespace(description);
    p.condition = condition.empty() ? "New" : condition;
    p.price = price;
    p.discountPercent = (discountPercent >= 0.0 && discountPercent <= 90.0) ? discountPercent : 0.0;
    p.stock = stock;
    p.avgRating = 0.0;
    p.reviewCount = 0;
    p.popularity = 10;
    p.active = true;
    p.featured = featured;

    int idx = state_.products.size();
    state_.products.pushBack(p);
    productIndexById_.put(p.id, idx);
    categoryTree_.incrementDirectCount(p.categoryId);
    productGraph_.addVertex(p.id);
    if (p.featured) featuredRotation_.append(p.id);

    // Connect to another product in same category for BFS/DFS discovery
    for (int i = 0; i < state_.products.size() - 1; ++i) {
        if (state_.products[i].categoryId == p.categoryId) {
            productGraph_.addUndirectedEdge(p.id, state_.products[i].id, "same-category");
            state_.graphEdges.pushBack(GraphEdgeRecord{p.id, state_.products[i].id, "same-category"});
            storage_.saveGraphEdges(state_.graphEdges);
            break;
        }
    }

    storage_.saveProducts(state_.products);
    return ApiResult::success("Product created.", "{\"product\":" + productToJson(p) + "}");
}

ApiResult MarketplaceEngine::updateProduct(const std::string& token,
                                           const std::string& productId,
                                           const std::string& title,
                                           const std::string& description,
                                           double price,
                                           double discountPercent,
                                           int stock,
                                           bool active) {
    models::User* u = authenticate(token);
    if (!u) return ApiResult::error(401, "Authentication required.");

    models::Product* p = findProductById(productId);
    if (!p) return ApiResult::error(404, "Product not found.");

    // Strict seller ownership check (admin can also deactivate)
    if (u->role() == models::UserRole::Seller) {
        if (p->sellerId != u->id()) {
            return ApiResult::error(403, "Policy violation: sellers can only edit their own products.");
        }
    } else if (u->role() != models::UserRole::Admin) {
        return ApiResult::error(403, "Only the owning seller or admin can modify listings.");
    }

    if (price <= 0.0 || stock < 0) {
        return ApiResult::error(400, "Price must be > 0 and stock >= 0.");
    }

    if (!trimWhitespace(title).empty()) p->title = trimWhitespace(title);
    if (!trimWhitespace(description).empty()) p->description = trimWhitespace(description);
    p->price = price;
    p->discountPercent = (discountPercent >= 0.0 && discountPercent <= 90.0) ? discountPercent : 0.0;
    p->stock = stock;
    p->active = active;

    storage_.saveProducts(state_.products);
    return ApiResult::success("Product updated.", "{\"product\":" + productToJson(*p) + "}");
}

// ======================= Cart, Stack Undo & Checkout =======================

PricingSummary MarketplaceEngine::computePricing(const models::Cart& cart, const std::string& couponCode) const {
    PricingSummary sum{0.0, 0.0, 0.0, 0.0, false, "No coupon applied"};
    for (int i = 0; i < cart.items.size(); ++i) {
        const models::Product* p = findProductByIdConst(cart.items[i].productId);
        if (p && p->active) {
            sum.subtotal += p->effectivePrice() * cart.items[i].quantity;
        }
    }
    if (sum.subtotal > 0.0) {
        sum.deliveryFee = (sum.subtotal >= 15000.0) ? 0.0 : 250.0;
    }

    std::string code = dsa::toLowerCopy(trimWhitespace(couponCode));
    if (!code.empty()) {
        int* cIdx = couponIndexByCode_.find(code);
        if (!cIdx) {
            sum.couponNote = "Coupon code not found.";
        } else {
            const auto& c = state_.coupons[*cIdx];
            if (!c.active) {
                sum.couponNote = "Coupon is inactive.";
            } else if (sum.subtotal < c.minOrderAmount) {
                sum.couponNote = "Minimum order of Rs. " + std::to_string(static_cast<int>(c.minOrderAmount)) + " required.";
            } else {
                sum.couponApplied = true;
                sum.discountAmount = sum.subtotal * (c.discountPercent / 100.0);
                if (c.freeShipping) sum.deliveryFee = 0.0;
                sum.couponNote = c.code + " applied: " + c.description;
            }
        }
    }
    sum.total = sum.subtotal - sum.discountAmount + sum.deliveryFee;
    if (sum.total < 0.0) sum.total = 0.0;
    return sum;
}

ApiResult MarketplaceEngine::getCart(const std::string& token, const std::string& couponCode) {
    models::User* u = authenticate(token);
    if (!u || u->role() != models::UserRole::Buyer) {
        return ApiResult::error(403, "Buyer authentication required to view cart.");
    }
    models::Cart* cart = getOrCreateCart(u->id());
    PricingSummary pricing = computePricing(*cart, couponCode);

    std::ostringstream oss;
    oss << "{\"items\":[";
    for (int i = 0; i < cart->items.size(); ++i) {
        if (i > 0) oss << ",";
        const auto& it = cart->items[i];
        const models::Product* p = findProductByIdConst(it.productId);
        double unit = p ? p->effectivePrice() : 0.0;
        oss << "{"
            << "\"productId\":" << jsonStr(it.productId) << ","
            << "\"title\":" << jsonStr(p ? p->title : it.productId) << ","
            << "\"stock\":" << (p ? p->stock : 0) << ","
            << "\"quantity\":" << it.quantity << ","
            << "\"unitPrice\":" << jsonNum(unit) << ","
            << "\"lineTotal\":" << jsonNum(unit * it.quantity)
            << "}";
    }
    oss << "],\"undoDepth\":" << cart->undoStack.size()
        << ",\"pricing\":{"
        << "\"subtotal\":" << jsonNum(pricing.subtotal) << ","
        << "\"discountAmount\":" << jsonNum(pricing.discountAmount) << ","
        << "\"deliveryFee\":" << jsonNum(pricing.deliveryFee) << ","
        << "\"total\":" << jsonNum(pricing.total) << ","
        << "\"couponApplied\":" << (pricing.couponApplied ? "true" : "false") << ","
        << "\"couponNote\":" << jsonStr(pricing.couponNote)
        << "}}";
    return ApiResult::success("Cart loaded.", oss.str());
}

ApiResult MarketplaceEngine::addToCart(const std::string& token, const std::string& productId, int deltaQty) {
    models::User* u = authenticate(token);
    if (!u || u->role() != models::UserRole::Buyer) {
        return ApiResult::error(403, "Only buyers can add products to a cart.");
    }
    models::Cart* cart = getOrCreateCart(u->id());
    int currentQty = cart->getQuantity(productId);
    return setCartQuantity(token, productId, currentQty + deltaQty);
}

ApiResult MarketplaceEngine::setCartQuantity(const std::string& token, const std::string& productId, int newQty) {
    models::User* u = authenticate(token);
    if (!u || u->role() != models::UserRole::Buyer) {
        return ApiResult::error(403, "Only buyers can modify their cart.");
    }
    const models::Product* p = findProductByIdConst(productId);
    if (!p || !p->active) {
        return ApiResult::error(404, "Product is unavailable.");
    }
    if (newQty < 0) newQty = 0;
    if (newQty > p->stock) {
        return ApiResult::error(400, "Requested quantity (" + std::to_string(newQty) +
                                     ") exceeds available stock (" + std::to_string(p->stock) + ").");
    }

    models::Cart* cart = getOrCreateCart(u->id());
    int prevQty = cart->getQuantity(productId);
    if (prevQty == newQty) {
        return getCart(token);
    }

    std::string actionType = (prevQty == 0) ? "ADD" : (newQty == 0 ? "REMOVE" : "UPDATE");
    models::CartAction action(actionType, productId, prevQty, newQty);
    cart->undoStack.push(action);
    cart->undoAuditStack.push(action);
    cart->setQuantityRaw(productId, newQty);
    storage_.saveCarts(state_.carts);

    recordMetric(dsa::DsaMetric("ArrayStack + LinkedStack", "LIFO Push", "cartUpdate",
                                cart->undoStack.size(), 1, "O(1)",
                                "Pushed " + actionType + " action for " + productId + " onto undo stacks"));

    return getCart(token);
}

ApiResult MarketplaceEngine::undoCartAction(const std::string& token) {
    models::User* u = authenticate(token);
    if (!u || u->role() != models::UserRole::Buyer) {
        return ApiResult::error(403, "Buyer authentication required.");
    }
    models::Cart* cart = getOrCreateCart(u->id());
    if (cart->undoStack.empty()) {
        return ApiResult::error(400, "Nothing to undo in cart history.");
    }

    models::CartAction act = cart->undoStack.pop();
    if (!cart->undoAuditStack.empty()) cart->undoAuditStack.pop();

    // Validate restored quantity against current stock
    const models::Product* p = findProductByIdConst(act.productId);
    int restoreQty = act.previousQty;
    if (p && restoreQty > p->stock) restoreQty = p->stock;
    cart->setQuantityRaw(act.productId, restoreQty);
    storage_.saveCarts(state_.carts);

    recordMetric(dsa::DsaMetric("ArrayStack + LinkedStack", "LIFO Pop (Undo)", "undoCartAction",
                                cart->undoStack.size() + 1, 1, "O(1)",
                                "Reverted " + act.actionType + " on " + act.productId +
                                " back to qty=" + std::to_string(restoreQty)));

    return getCart(token);
}

ApiResult MarketplaceEngine::checkout(const std::string& token,
                                      const std::string& shippingAddress,
                                      const std::string& couponCode) {
    models::User* u = authenticate(token);
    if (!u || u->role() != models::UserRole::Buyer) {
        return ApiResult::error(403, "Buyer authentication required.");
    }
    models::Cart* cart = getOrCreateCart(u->id());
    if (cart->items.empty()) {
        return ApiResult::error(400, "Your cart is empty.");
    }
    std::string addr = trimWhitespace(shippingAddress);
    if (addr.empty()) addr = "Campus Hostel, GIKI Topi";

    // Atomic stock validation pass
    for (int i = 0; i < cart->items.size(); ++i) {
        const auto& ci = cart->items[i];
        models::Product* p = findProductById(ci.productId);
        if (!p || !p->active) {
            return ApiResult::error(400, "Product " + ci.productId + " is no longer available.");
        }
        if (ci.quantity <= 0 || ci.quantity > p->stock) {
            return ApiResult::error(400, "Insufficient stock for '" + p->title +
                                         "'. Available: " + std::to_string(p->stock) +
                                         ", requested: " + std::to_string(ci.quantity));
        }
    }

    PricingSummary pricing = computePricing(*cart, couponCode);
    models::Order order;
    order.id = nextId("ORD");
    order.buyerId = u->id();
    order.status = "Placed";
    order.couponCode = pricing.couponApplied ? dsa::toLowerCopy(trimWhitespace(couponCode)) : "";
    for (std::size_t k = 0; k < order.couponCode.size(); ++k) {
        order.couponCode[k] = static_cast<char>(std::toupper(static_cast<unsigned char>(order.couponCode[k])));
    }
    order.subtotal = pricing.subtotal;
    order.discountAmount = pricing.discountAmount;
    order.deliveryFee = pricing.deliveryFee;
    order.total = pricing.total;
    order.shippingAddress = addr;
    order.createdAt = nowTimestamp();
    order.updatedAt = order.createdAt;
    order.statusHistory = "Placed";

    // Deduct stock & build order items
    for (int i = 0; i < cart->items.size(); ++i) {
        const auto& ci = cart->items[i];
        models::Product* p = findProductById(ci.productId);
        p->stock -= ci.quantity;
        p->popularity += ci.quantity * 2;

        models::OrderItem oi;
        oi.productId = p->id;
        oi.sellerId = p->sellerId;
        oi.productTitle = p->title;
        oi.quantity = ci.quantity;
        oi.unitPrice = p->effectivePrice();
        order.items.pushBack(oi);
    }

    // Clear cart & undo stacks
    cart->items.clear();
    cart->undoStack.clear();
    cart->undoAuditStack.clear();

    // Grant loyalty reward points
    auto* buyer = static_cast<models::Buyer*>(u);
    buyer->addRewardPoints(static_cast<int>(order.total / 200.0));

    int oIdx = state_.orders.size();
    state_.orders.pushBack(order);
    orderIndexById_.put(order.id, oIdx);

    pendingOrderQueue_.enqueue(order.id);
    notificationQueue_.enqueue("New order " + order.id + " placed by " + buyer->name());

    storage_.saveProducts(state_.products);
    storage_.saveOrders(state_.orders);
    storage_.saveCarts(state_.carts);
    storage_.saveUsers(state_.users);

    recordMetric(dsa::DsaMetric("CircularArrayQueue + LinkedQueue", "FIFO Enqueue", "checkout",
                                pendingOrderQueue_.size(), 1, "O(1)",
                                "Enqueued order " + order.id + " and notification job"));

    return ApiResult::success("Order placed successfully!", "{\"order\":" + orderToJson(order) + "}");
}

// ======================= Orders, Queue & Graph Transitions =======================

ApiResult MarketplaceEngine::getOrders(const std::string& token) {
    models::User* u = authenticate(token);
    if (!u) return ApiResult::error(401, "Authentication required.");

    std::ostringstream oss;
    oss << "{\"orders\":[";
    int count = 0;
    for (int i = state_.orders.size() - 1; i >= 0; --i) {
        const auto& o = state_.orders[i];
        bool allowed = false;
        if (u->role() == models::UserRole::Admin) allowed = true;
        else if (u->role() == models::UserRole::Buyer && o.buyerId == u->id()) allowed = true;
        else if (u->role() == models::UserRole::Seller && o.involvesSeller(u->id())) allowed = true;

        if (allowed) {
            if (count++ > 0) oss << ",";
            oss << orderToJson(o);
        }
    }
    oss << "]}";
    return ApiResult::success("Orders loaded.", oss.str());
}

ApiResult MarketplaceEngine::processNextOrderInQueue(const std::string& token) {
    models::User* u = authenticate(token);
    if (!u || (u->role() != models::UserRole::Seller && u->role() != models::UserRole::Admin)) {
        return ApiResult::error(403, "Only sellers or admins can dequeue pending orders.");
    }
    if (pendingOrderQueue_.empty()) {
        return ApiResult::error(400, "Pending order queue is currently empty.");
    }

    // Dequeue FIFO until we find an order still in Placed state (or matching seller)
    std::string orderId = pendingOrderQueue_.dequeue();
    models::Order* order = findOrderById(orderId);
    recordMetric(dsa::DsaMetric("CircularArrayQueue", "FIFO Dequeue", "processOrderQueue",
                                pendingOrderQueue_.size() + 1, 1, "O(1)",
                                "Dequeued order " + orderId + " for confirmation"));

    if (!order || order->status != "Placed") {
        return ApiResult::success("Dequeued stale entry " + orderId + ".", "{\"processedOrderId\":" + jsonStr(orderId) + "}");
    }
    if (u->role() == models::UserRole::Seller && !order->involvesSeller(u->id())) {
        // Put back if another seller owns it
        pendingOrderQueue_.enqueue(orderId);
        return ApiResult::error(403, "Next queued order (" + orderId + ") belongs to another seller.");
    }

    order->status = "Confirmed";
    order->updatedAt = nowTimestamp();
    order->statusHistory += "->Confirmed";
    notificationQueue_.enqueue("Order " + order->id + " confirmed via FIFO queue");
    storage_.saveOrders(state_.orders);

    return ApiResult::success("Order " + order->id + " dequeued and Confirmed.",
                              "{\"order\":" + orderToJson(*order) + "}");
}

ApiResult MarketplaceEngine::updateOrderStatus(const std::string& token,
                                               const std::string& orderId,
                                               const std::string& nextStatus) {
    models::User* u = authenticate(token);
    if (!u) return ApiResult::error(401, "Authentication required.");

    models::Order* order = findOrderById(orderId);
    if (!order) return ApiResult::error(404, "Order not found.");

    // Check role permission for the requested transition
    if (nextStatus == "Cancelled") {
        bool isOwnerBuyer = (u->role() == models::UserRole::Buyer && order->buyerId == u->id());
        bool isOwnerSeller = (u->role() == models::UserRole::Seller && order->involvesSeller(u->id()));
        if (!isOwnerBuyer && !isOwnerSeller && u->role() != models::UserRole::Admin) {
            return ApiResult::error(403, "You are not authorized to cancel this order.");
        }
    } else if (nextStatus == "Refunded") {
        if (u->role() != models::UserRole::Admin &&
            !(u->role() == models::UserRole::Seller && order->involvesSeller(u->id()))) {
            return ApiResult::error(403, "Only admin or the seller can approve a refund.");
        }
    } else if (nextStatus == "ReturnRequested") {
        if (u->role() != models::UserRole::Buyer || order->buyerId != u->id()) {
            return ApiResult::error(403, "Only the owning buyer can request a return.");
        }
    } else {
        if (u->role() == models::UserRole::Seller && !order->involvesSeller(u->id())) {
            return ApiResult::error(403, "Sellers can only update their own orders.");
        }
        if (u->role() == models::UserRole::Buyer) {
            return ApiResult::error(403, "Buyers cannot advance fulfillment status.");
        }
    }

    // Validate transition via OrderState AdjacencyGraph
    int graphSteps = 0;
    if (!orderStateGraph_.hasDirectedEdge(order->status, nextStatus, &graphSteps)) {
        return ApiResult::error(400, "Invalid order state transition: '" + order->status +
                                     "' -> '" + nextStatus + "' is not permitted.");
    }

    recordMetric(dsa::DsaMetric("AdjacencyGraph", "Directed Edge Validation", "updateOrderStatus",
                                orderStateGraph_.vertexCount(), graphSteps, "O(V + E)",
                                "Verified valid transition " + order->status + " -> " + nextStatus));

    // Restore stock on cancellation or refund
    if (nextStatus == "Cancelled" || nextStatus == "Refunded") {
        for (int i = 0; i < order->items.size(); ++i) {
            models::Product* p = findProductById(order->items[i].productId);
            if (p) p->stock += order->items[i].quantity;
        }
        storage_.saveProducts(state_.products);
    }

    order->status = nextStatus;
    order->updatedAt = nowTimestamp();
    order->statusHistory += "->" + nextStatus;
    storage_.saveOrders(state_.orders);

    if (u->role() == models::UserRole::Admin) {
        appendAuditLog(u->id(), "ORDER_STATUS", order->id, "Changed status to " + nextStatus);
    }

    return ApiResult::success("Order updated to " + nextStatus + ".", "{\"order\":" + orderToJson(*order) + "}");
}

ApiResult MarketplaceEngine::requestOrderReturn(const std::string& token,
                                                const std::string& orderId,
                                                const std::string& reason) {
    models::User* u = authenticate(token);
    if (!u || u->role() != models::UserRole::Buyer) {
        return ApiResult::error(403, "Buyer authentication required.");
    }
    ApiResult res = updateOrderStatus(token, orderId, "ReturnRequested");
    if (!res.ok) return res;

    models::Report rep;
    rep.id = nextId("REP");
    rep.reporterId = u->id();
    rep.targetType = "return";
    rep.targetId = orderId;
    rep.reason = trimWhitespace(reason).empty() ? "Buyer requested return/refund." : trimWhitespace(reason);
    rep.status = "Pending";
    rep.resolutionNote = "";
    rep.createdAt = nowTimestamp();
    state_.reports.pushBack(rep);
    storage_.saveReports(state_.reports);
    return res;
}

// ======================= Reviews & Offers =======================

ApiResult MarketplaceEngine::submitReview(const std::string& token,
                                          const std::string& orderId,
                                          const std::string& productId,
                                          int rating,
                                          const std::string& comment) {
    models::User* u = authenticate(token);
    if (!u || u->role() != models::UserRole::Buyer) {
        return ApiResult::error(403, "Only buyers can submit product reviews.");
    }
    if (rating < 1 || rating > 5) {
        return ApiResult::error(400, "Rating must be between 1 and 5 stars.");
    }
    models::Order* order = findOrderById(orderId);
    if (!order || order->buyerId != u->id()) {
        return ApiResult::error(404, "Order not found for your account.");
    }
    if (order->status != "Delivered") {
        return ApiResult::error(403, "Fair review policy: you can only review Delivered purchases.");
    }
    if (!order->containsProduct(productId)) {
        return ApiResult::error(400, "This product was not part of the specified order.");
    }
    for (int i = 0; i < state_.reviews.size(); ++i) {
        if (state_.reviews[i].orderId == orderId && state_.reviews[i].productId == productId) {
            return ApiResult::error(409, "Fair review policy: duplicate review blocked for this order item.");
        }
    }

    models::Review rev;
    rev.id = nextId("REV");
    rev.productId = productId;
    rev.orderId = orderId;
    rev.buyerId = u->id();
    rev.buyerName = u->name();
    rev.rating = rating;
    rev.comment = trimWhitespace(comment).empty() ? "Great product!" : trimWhitespace(comment);
    rev.createdAt = nowTimestamp();
    state_.reviews.pushBack(rev);

    recalculateProductRating(productId);
    storage_.saveReviews(state_.reviews);
    storage_.saveProducts(state_.products);

    return ApiResult::success("Review submitted and product rating updated.");
}

ApiResult MarketplaceEngine::spinLuckyDraw(const std::string& token) {
    models::User* u = authenticate(token);
    if (!u || u->role() != models::UserRole::Buyer) {
        return ApiResult::error(403, "Sign in as a buyer to spin the rewards wheel.");
    }
    auto* buyer = static_cast<models::Buyer*>(u);
    if (buyer->rewardPoints() < 25) {
        return ApiResult::error(400, "Need at least 25 reward points to spin (earn points on orders!).");
    }
    buyer->addRewardPoints(-25);

    const char* prizes[] = {"DARAZ10", "FREE50", "VIP20", "BONUS50PTS"};
    int pick = (std::rand() + buyer->rewardPoints() + idCounter_) % 4;
    std::string prize = prizes[pick];
    std::string msg;
    if (prize == "BONUS50PTS") {
        buyer->addRewardPoints(50);
        msg = "You won +50 bonus reward points!";
    } else {
        msg = "Unlocked coupon code: " + prize + "!";
    }
    storage_.saveUsers(state_.users);
    return ApiResult::success(msg, "{\"prize\":" + jsonStr(prize) + ",\"rewardPoints\":" + std::to_string(buyer->rewardPoints()) + "}");
}

ApiResult MarketplaceEngine::getCoupons() const {
    std::ostringstream oss;
    oss << "{\"coupons\":[";
    for (int i = 0; i < state_.coupons.size(); ++i) {
        if (i > 0) oss << ",";
        const auto& c = state_.coupons[i];
        oss << "{"
            << "\"code\":" << jsonStr(c.code) << ","
            << "\"description\":" << jsonStr(c.description) << ","
            << "\"discountPercent\":" << jsonNum(c.discountPercent) << ","
            << "\"minOrderAmount\":" << jsonNum(c.minOrderAmount) << ","
            << "\"freeShipping\":" << (c.freeShipping ? "true" : "false")
            << "}";
    }
    oss << "]}";
    return ApiResult::success("Coupons loaded.", oss.str());
}

// ======================= Private Buyer-Seller Chat =======================

ApiResult MarketplaceEngine::startConversation(const std::string& token,
                                               const std::string& productId,
                                               const std::string& initialMessage) {
    models::User* u = authenticate(token);
    if (!u || u->role() != models::UserRole::Buyer) {
        return ApiResult::error(403, "Buyers can initiate chats from a product page.");
    }
    const models::Product* p = findProductByIdConst(productId);
    if (!p) return ApiResult::error(404, "Product not found.");

    // Reuse existing conversation between this buyer & seller for this product if present
    models::Conversation* target = nullptr;
    for (int i = 0; i < state_.conversations.size(); ++i) {
        auto* c = state_.conversations[i];
        if (c->buyerId == u->id() && c->sellerId == p->sellerId && c->productId == productId) {
            target = c;
            break;
        }
    }

    if (!target) {
        target = new models::Conversation();
        target->id = nextId("CONV");
        target->buyerId = u->id();
        target->sellerId = p->sellerId;
        target->productId = productId;
        int idx = state_.conversations.size();
        state_.conversations.pushBack(target);
        convIndexById_.put(target->id, idx);
    }

    if (!trimWhitespace(initialMessage).empty()) {
        models::Message m;
        m.id = nextId("MSG");
        m.conversationId = target->id;
        m.senderId = u->id();
        m.senderName = u->name();
        m.text = trimWhitespace(initialMessage);
        m.timestamp = nowTimestamp();
        target->messages.append(m);
        recordMetric(dsa::DsaMetric("SinglyLinkedList", "O(1) Tail Append", "sendMessage",
                                    target->messages.size(), 1, "O(1)",
                                    "Appended message to conversation " + target->id));
    }

    storage_.saveConversations(state_.conversations);
    return ApiResult::success("Conversation ready.", "{\"conversation\":" + conversationToJson(target) + "}");
}

ApiResult MarketplaceEngine::getConversations(const std::string& token) {
    models::User* u = authenticate(token);
    if (!u) return ApiResult::error(401, "Authentication required.");

    std::ostringstream oss;
    oss << "{\"conversations\":[";
    int count = 0;
    for (int i = 0; i < state_.conversations.size(); ++i) {
        const auto* c = state_.conversations[i];
        // Privacy policy: chats are strictly private to participants (Admin sees only reported chats)
        bool allowed = c->isParticipant(u->id()) || (u->role() == models::UserRole::Admin && c->reported);
        if (allowed) {
            if (count++ > 0) oss << ",";
            oss << conversationToJson(c);
        }
    }
    oss << "]}";
    return ApiResult::success("Conversations loaded.", oss.str());
}

ApiResult MarketplaceEngine::sendMessage(const std::string& token,
                                         const std::string& conversationId,
                                         const std::string& text) {
    models::User* u = authenticate(token);
    if (!u) return ApiResult::error(401, "Authentication required.");

    int steps = 0;
    int* cIdx = convIndexById_.find(conversationId, &steps);
    if (!cIdx) return ApiResult::error(404, "Conversation not found.");
    models::Conversation* conv = state_.conversations[*cIdx];

    if (!conv->isParticipant(u->id())) {
        return ApiResult::error(403, "Privacy policy: only conversation participants can send messages.");
    }
    if (conv->blocked) {
        return ApiResult::error(403, "This conversation has been blocked.");
    }
    std::string body = trimWhitespace(text);
    if (body.empty()) return ApiResult::error(400, "Message cannot be empty.");

    models::Message m;
    m.id = nextId("MSG");
    m.conversationId = conv->id;
    m.senderId = u->id();
    m.senderName = u->name();
    m.text = body;
    m.timestamp = nowTimestamp();
    conv->messages.append(m);

    notificationQueue_.enqueue("New message in " + conv->id + " from " + u->name());
    storage_.saveConversations(state_.conversations);

    recordMetric(dsa::DsaMetric("SinglyLinkedList", "O(1) Tail Append", "sendMessage",
                                conv->messages.size(), 1, "O(1)",
                                "Appended message node to conversation " + conv->id));

    return ApiResult::success("Message sent.", "{\"conversation\":" + conversationToJson(conv) + "}");
}

ApiResult MarketplaceEngine::reportConversation(const std::string& token,
                                                const std::string& conversationId,
                                                const std::string& reason) {
    models::User* u = authenticate(token);
    if (!u) return ApiResult::error(401, "Authentication required.");
    int* cIdx = convIndexById_.find(conversationId);
    if (!cIdx) return ApiResult::error(404, "Conversation not found.");
    models::Conversation* conv = state_.conversations[*cIdx];
    if (!conv->isParticipant(u->id())) {
        return ApiResult::error(403, "Only participants can report this conversation.");
    }
    conv->reported = true;
    storage_.saveConversations(state_.conversations);
    return submitReport(token, "chat", conversationId, reason);
}

// ======================= Admin & Policies =======================

ApiResult MarketplaceEngine::submitReport(const std::string& token,
                                          const std::string& targetType,
                                          const std::string& targetId,
                                          const std::string& reason) {
    models::User* u = authenticate(token);
    if (!u) return ApiResult::error(401, "Authentication required.");
    if (trimWhitespace(reason).empty()) {
        return ApiResult::error(400, "Please provide a reason for the report.");
    }

    models::Report rep;
    rep.id = nextId("REP");
    rep.reporterId = u->id();
    rep.targetType = targetType.empty() ? "product" : targetType;
    rep.targetId = targetId;
    rep.reason = trimWhitespace(reason);
    rep.status = "Pending";
    rep.resolutionNote = "";
    rep.createdAt = nowTimestamp();
    state_.reports.pushBack(rep);
    storage_.saveReports(state_.reports);
    return ApiResult::success("Report submitted to moderation team.");
}

ApiResult MarketplaceEngine::getAdminDashboard(const std::string& token) {
    models::User* u = authenticate(token);
    if (!u || u->role() != models::UserRole::Admin) {
        return ApiResult::error(403, "Administrator authentication required.");
    }

    std::ostringstream oss;
    oss << "{\"users\":[";
    for (int i = 0; i < state_.users.size(); ++i) {
        if (i > 0) oss << ",";
        oss << userToJson(state_.users[i]);
    }
    oss << "],\"reports\":[";
    for (int i = state_.reports.size() - 1; i >= 0; --i) {
        if (i < state_.reports.size() - 1) oss << ",";
        const auto& r = state_.reports[i];
        oss << "{"
            << "\"id\":" << jsonStr(r.id) << ","
            << "\"reporterId\":" << jsonStr(r.reporterId) << ","
            << "\"targetType\":" << jsonStr(r.targetType) << ","
            << "\"targetId\":" << jsonStr(r.targetId) << ","
            << "\"reason\":" << jsonStr(r.reason) << ","
            << "\"status\":" << jsonStr(r.status) << ","
            << "\"resolutionNote\":" << jsonStr(r.resolutionNote) << ","
            << "\"createdAt\":" << jsonStr(r.createdAt)
            << "}";
    }
    oss << "],\"auditLogs\":[";
    for (int i = state_.auditLogs.size() - 1; i >= 0; --i) {
        if (i < state_.auditLogs.size() - 1) oss << ",";
        const auto& l = state_.auditLogs[i];
        oss << "{"
            << "\"id\":" << jsonStr(l.id) << ","
            << "\"adminId\":" << jsonStr(l.adminId) << ","
            << "\"action\":" << jsonStr(l.action) << ","
            << "\"targetId\":" << jsonStr(l.targetId) << ","
            << "\"detail\":" << jsonStr(l.detail) << ","
            << "\"timestamp\":" << jsonStr(l.timestamp)
            << "}";
    }
    oss << "]}";
    return ApiResult::success("Admin dashboard loaded.", oss.str());
}

ApiResult MarketplaceEngine::resolveReport(const std::string& token,
                                           const std::string& reportId,
                                           const std::string& decision,
                                           const std::string& note) {
    models::User* u = authenticate(token);
    if (!u || u->role() != models::UserRole::Admin) {
        return ApiResult::error(403, "Administrator authentication required.");
    }

    models::Report* rep = nullptr;
    for (int i = 0; i < state_.reports.size(); ++i) {
        if (state_.reports[i].id == reportId) {
            rep = &state_.reports[i];
            break;
        }
    }
    if (!rep) return ApiResult::error(404, "Report not found.");

    if (decision == "remove_listing" && rep->targetType == "product") {
        models::Product* p = findProductById(rep->targetId);
        if (p) {
            p->active = false;
            storage_.saveProducts(state_.products);
        }
        rep->status = "Resolved";
    } else if (decision == "block_chat" && rep->targetType == "chat") {
        int* cIdx = convIndexById_.find(rep->targetId);
        if (cIdx) {
            state_.conversations[*cIdx]->blocked = true;
            storage_.saveConversations(state_.conversations);
        }
        rep->status = "Resolved";
    } else if (decision == "approve_refund" && rep->targetType == "return") {
        updateOrderStatus(token, rep->targetId, "Refunded");
        rep->status = "Resolved";
    } else if (decision == "dismiss") {
        rep->status = "Dismissed";
    } else {
        rep->status = "Resolved";
    }

    rep->resolutionNote = trimWhitespace(note).empty() ? ("Action: " + decision) : trimWhitespace(note);
    storage_.saveReports(state_.reports);
    appendAuditLog(u->id(), "RESOLVE_REPORT", rep->id, decision + " on " + rep->targetType + " " + rep->targetId);

    return ApiResult::success("Report updated.");
}

ApiResult MarketplaceEngine::toggleUserActive(const std::string& token, const std::string& targetUserId) {
    models::User* u = authenticate(token);
    if (!u || u->role() != models::UserRole::Admin) {
        return ApiResult::error(403, "Administrator authentication required.");
    }
    if (u->id() == targetUserId) {
        return ApiResult::error(400, "Admin cannot suspend their own account.");
    }
    models::User* target = findUserById(targetUserId);
    if (!target) return ApiResult::error(404, "User not found.");

    target->setActive(!target->isActive());
    storage_.saveUsers(state_.users);
    appendAuditLog(u->id(), target->isActive() ? "ACTIVATE_USER" : "SUSPEND_USER",
                   target->id(), "Updated status for " + target->email());

    return ApiResult::success(target->isActive() ? "User activated." : "User suspended.");
}

// ======================= DSA Inspector & Metrics =======================

ApiResult MarketplaceEngine::getDsaSnapshot(const std::string& token, const std::string& sampleProductId) {
    std::string pid = sampleProductId.empty() ? "PRD-101" : sampleProductId;
    if (!findProductByIdConst(pid) && !state_.products.empty()) {
        pid = state_.products[0].id;
    }

    int bfsSteps = 0, dfsSteps = 0, catSteps = 0;
    auto bfsRes = productGraph_.bfs(pid, 5, &bfsSteps);
    auto dfsRes = productGraph_.dfs(pid, 5, &dfsSteps);
    auto cats = categoryTree_.traversePreOrder(&catSteps);

    models::User* u = authenticate(token);
    int undoDepth = 0;
    if (u && u->role() == models::UserRole::Buyer) {
        undoDepth = getOrCreateCart(u->id())->undoStack.size();
    }

    std::ostringstream oss;
    oss << "{"
        << "\"hashTable\":{"
        << "\"productsIndexed\":" << productIndexById_.size() << ","
        << "\"bucketCount\":" << productIndexById_.bucketCount() << ","
        << "\"nonEmptyBuckets\":" << productIndexById_.nonEmptyBuckets() << ","
        << "\"collisions\":" << productIndexById_.collisionCount() << ","
        << "\"maxChainLength\":" << productIndexById_.maxChainLength()
        << "},"
        << "\"queues\":{"
        << "\"pendingOrderQueueSize\":" << pendingOrderQueue_.size() << ","
        << "\"pendingOrders\":[";
    int pqIdx = 0;
    pendingOrderQueue_.traverse([&](const std::string& oid) {
        if (pqIdx++ > 0) oss << ",";
        oss << jsonStr(oid);
    });
    oss << "],\"notificationQueueSize\":" << notificationQueue_.size() << ","
        << "\"recentNotifications\":[";
    int nqIdx = 0;
    notificationQueue_.traverse([&](const std::string& msg) {
        if (nqIdx++ > 0) oss << ",";
        oss << jsonStr(msg);
    });
    oss << "]},"
        << "\"stacks\":{\"cartUndoStackDepth\":" << undoDepth << "},"
        << "\"circularFeatured\":{\"count\":" << featuredRotation_.size() << ",\"items\":[";
    int fIdx = 0;
    featuredRotation_.traverseAll([&](const std::string& fid) {
        if (fIdx++ > 0) oss << ",";
        oss << jsonStr(fid);
    });
    oss << "]},"
        << "\"categoryTree\":{\"nodeCount\":" << cats.size() << ",\"traversalSteps\":" << catSteps << "},"
        << "\"productGraph\":{"
        << "\"vertices\":" << productGraph_.vertexCount() << ","
        << "\"edges\":" << productGraph_.edgeCount() << ","
        << "\"sampleStart\":" << jsonStr(pid) << ","
        << "\"bfsSteps\":" << bfsSteps << ","
        << "\"bfsOrder\":[";
    for (int i = 0; i < bfsRes.size(); ++i) {
        if (i > 0) oss << ",";
        oss << jsonStr(bfsRes[i]);
    }
    oss << "],\"dfsSteps\":" << dfsSteps << ",\"dfsOrder\":[";
    for (int i = 0; i < dfsRes.size(); ++i) {
        if (i > 0) oss << ",";
        oss << jsonStr(dfsRes[i]);
    }
    oss << "]},"
        << "\"recentMetrics\":[";
    for (int i = metrics_.size() - 1; i >= 0; --i) {
        if (i < metrics_.size() - 1) oss << ",";
        const auto& m = metrics_[i];
        oss << "{"
            << "\"structure\":" << jsonStr(m.structure) << ","
            << "\"algorithm\":" << jsonStr(m.algorithm) << ","
            << "\"operation\":" << jsonStr(m.operation) << ","
            << "\"inputSize\":" << m.inputSize << ","
            << "\"steps\":" << m.steps << ","
            << "\"timeComplexity\":" << jsonStr(m.timeComplexity) << ","
            << "\"detail\":" << jsonStr(m.detail)
            << "}";
    }
    oss << "]}";
    return ApiResult::success("DSA snapshot ready.", oss.str());
}

} // namespace backend
} // namespace bb
