#include "FileStorage.h"
#include "SecurityUtil.h"
#include <cstdlib>
#include <fstream>
#include <sstream>
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

namespace bb {
namespace backend {

namespace {

void ensureDirectoryExists(const std::string& dir) {
    if (dir.empty()) return;
#ifdef _WIN32
    _mkdir(dir.c_str());
#else
    mkdir(dir.c_str(), 0755);
#endif
}

int parseIntSafe(const std::string& s, int def = 0) {
    if (s.empty()) return def;
    return std::atoi(s.c_str());
}

double parseDoubleSafe(const std::string& s, double def = 0.0) {
    if (s.empty()) return def;
    return std::atof(s.c_str());
}

bool parseBoolSafe(const std::string& s, bool def = false) {
    if (s == "1" || s == "true") return true;
    if (s == "0" || s == "false") return false;
    return def;
}

} // namespace

FileStorage::FileStorage(const std::string& dataDir) : dataDir_(dataDir) {
    ensureDirectoryExists(dataDir_);
}

std::string FileStorage::pathFor(const std::string& filename) const {
    if (dataDir_.empty()) return filename;
    char last = dataDir_[dataDir_.size() - 1];
    if (last == '/' || last == '\\') return dataDir_ + filename;
    return dataDir_ + "/" + filename;
}

bool FileStorage::fileExists(const std::string& path) const {
    std::ifstream in(path.c_str());
    return in.good();
}

bool FileStorage::hasExistingDataset() const {
    return fileExists(pathFor("users.txt")) && fileExists(pathFor("products.txt"));
}

void FileStorage::seedDefaultData(PersistedState& state) const {
    state.clearOwned();
    state.shops.clear();
    state.categories.clear();
    state.products.clear();
    state.coupons.clear();
    state.orders.clear();
    state.reviews.clear();
    state.reports.clear();
    state.auditLogs.clear();
    state.graphEdges.clear();

    // Users: Buyer, Two Sellers, Admin
    auto* buyer1 = new models::Buyer(
        "USR-B1", "Ayesha Khan", "buyer@bazaar.pk",
        hashSecret("buyer123"), "Favorite city?", hashSecret("islamabad"),
        true, "2026-12-01 09:00:00", 120);
    buyer1->recordViewedProduct("PRD-101");
    buyer1->recordViewedProduct("PRD-103");
    state.users.pushBack(buyer1);

    auto* seller1 = new models::Seller(
        "USR-S1", "Hamza Tariq", "seller@bazaar.pk",
        hashSecret("seller123"), "First pet name?", hashSecret("simba"),
        true, "2026-12-01 09:05:00", "SHP-1", true);
    state.users.pushBack(seller1);

    auto* seller2 = new models::Seller(
        "USR-S2", "Zara Malik", "zara@bazaar.pk",
        hashSecret("zara123"), "Birth month?", hashSecret("march"),
        true, "2026-12-01 09:10:00", "SHP-2", true);
    state.users.pushBack(seller2);

    auto* admin1 = new models::Admin(
        "USR-A1", "Platform Admin", "admin@bazaar.pk",
        hashSecret("admin123"), "Course code?", hashSecret("cs214"),
        true, "2026-12-01 08:30:00", 3);
    state.users.pushBack(admin1);

    // Shops
    models::Shop shop1;
    shop1.id = "SHP-1";
    shop1.sellerId = "USR-S1";
    shop1.name = "TechPulse Electronics";
    shop1.description = "Verified gadgets, mechanical keyboards, audio gear and laptop accessories.";
    shop1.location = "Islamabad";
    shop1.rating = 4.8;
    shop1.active = true;
    state.shops.pushBack(shop1);

    models::Shop shop2;
    shop2.id = "SHP-2";
    shop2.sellerId = "USR-S2";
    shop2.name = "Loom & Craft Studio";
    shop2.description = "Curated lifestyle essentials, backpacks, smartwatches and desk decor.";
    shop2.location = "Lahore";
    shop2.rating = 4.6;
    shop2.active = true;
    state.shops.pushBack(shop2);

    // Hierarchical Categories
    const CategoryRecord cats[] = {
        {"CAT-ELEC", "Electronics", "CAT-ROOT"},
        {"CAT-AUDIO", "Audio & Headphones", "CAT-ELEC"},
        {"CAT-PERIPH", "PC Peripherals", "CAT-ELEC"},
        {"CAT-WEAR", "Wearables", "CAT-ELEC"},
        {"CAT-LIFE", "Lifestyle & Bags", "CAT-ROOT"},
        {"CAT-BAGS", "Backpacks & Sleeves", "CAT-LIFE"},
        {"CAT-HOME", "Desk & Study", "CAT-ROOT"}
    };
    for (int i = 0; i < 7; ++i) state.categories.pushBack(cats[i]);

    // Products
    auto addProd = [&](const std::string& id, const std::string& sid, const std::string& shid,
                       const std::string& cid, const std::string& title, const std::string& desc,
                       const std::string& cond, double price, double disc, int stock,
                       double rating, int rcount, int pop, bool feat) {
        models::Product p;
        p.id = id; p.sellerId = sid; p.shopId = shid; p.categoryId = cid;
        p.title = title; p.description = desc; p.condition = cond;
        p.price = price; p.discountPercent = disc; p.stock = stock;
        p.avgRating = rating; p.reviewCount = rcount; p.popularity = pop;
        p.active = true; p.featured = feat;
        state.products.pushBack(p);
    };

    addProd("PRD-101", "USR-S1", "SHP-1", "CAT-AUDIO", "Aether ANC Wireless Headphones",
            "Active noise cancellation, 40-hour battery, USB-C fast charging and crisp studio drivers.",
            "New", 14500, 10, 18, 4.9, 1, 96, true);
    addProd("PRD-102", "USR-S1", "SHP-1", "CAT-PERIPH", "Kinetix 75% Mechanical Keyboard",
            "Hot-swappable tactile switches, aluminum frame, dual-mode Bluetooth and wired USB-C.",
            "New", 11800, 5, 12, 4.7, 0, 88, true);
    addProd("PRD-103", "USR-S1", "SHP-1", "CAT-PERIPH", "Precision Ergonomic Wireless Mouse",
            "Silent optical switches, 4000 DPI sensor, rechargeable battery for long coding sessions.",
            "New", 4900, 0, 25, 4.6, 0, 81, false);
    addProd("PRD-104", "USR-S1", "SHP-1", "CAT-WEAR", "PulseFit AMOLED Smartwatch",
            "1.43-inch AMOLED display, heart-rate tracking, 10-day battery and water resistance.",
            "New", 13200, 15, 9, 4.5, 0, 79, true);
    addProd("PRD-105", "USR-S1", "SHP-1", "CAT-PERIPH", "USB-C 8-in-1 Aluminum Hub",
            "4K HDMI output, 100W PD pass-through, Gigabit Ethernet and SD card reader.",
            "New", 6200, 0, 20, 4.4, 0, 67, false);
    addProd("PRD-106", "USR-S2", "SHP-2", "CAT-BAGS", "Nomad Water-Resistant Laptop Backpack",
            "Fits 16-inch laptops with padded compartment, hidden anti-theft pocket and USB port.",
            "New", 5800, 10, 15, 4.8, 0, 92, true);
    addProd("PRD-107", "USR-S2", "SHP-2", "CAT-HOME", "Minimalist LED Architect Desk Lamp",
            "Stepless dimming, warm-to-daylight color modes, clamp mount and zero-flicker beam.",
            "New", 4300, 0, 14, 4.5, 0, 64, false);
    addProd("PRD-108", "USR-S2", "SHP-2", "CAT-HOME", "Foldable Aluminum Laptop Riser",
            "6-angle ergonomic elevation, ventilated frame and non-slip silicone pads.",
            "New", 2950, 0, 30, 4.7, 0, 74, false);
    addProd("PRD-109", "USR-S2", "SHP-2", "CAT-BAGS", "Neoprene 15.6 Laptop Sleeve",
            "Plush microfiber interior, water-repellent exterior and accessory pouch.",
            "New", 2100, 0, 22, 4.3, 0, 52, false);
    addProd("PRD-110", "USR-S1", "SHP-1", "CAT-AUDIO", "StudioCondenser USB Microphone",
            "Cardioid pickup pattern, zero-latency headphone monitor and desktop boom stand.",
            "Refurbished", 8400, 12, 7, 4.4, 0, 58, false);

    // Product Relationship Graph Edges (related items for BFS/DFS)
    const GraphEdgeRecord edges[] = {
        {"PRD-101", "PRD-110", "audio-pair"},
        {"PRD-101", "PRD-104", "wireless-bundle"},
        {"PRD-102", "PRD-103", "desk-setup"},
        {"PRD-102", "PRD-105", "workstation"},
        {"PRD-102", "PRD-108", "ergonomic-setup"},
        {"PRD-103", "PRD-108", "ergonomic-setup"},
        {"PRD-105", "PRD-106", "commute-kit"},
        {"PRD-106", "PRD-109", "laptop-care"},
        {"PRD-107", "PRD-108", "study-desk"},
        {"PRD-104", "PRD-106", "travel-gear"}
    };
    for (int i = 0; i < 10; ++i) state.graphEdges.pushBack(edges[i]);

    // Coupons
    models::Coupon c1; c1.code = "DARAZ10"; c1.description = "10% off orders above Rs. 3,000"; c1.discountPercent = 10; c1.minOrderAmount = 3000; c1.freeShipping = false; c1.active = true;
    models::Coupon c2; c2.code = "FREE50"; c2.description = "Free delivery on orders above Rs. 2,000"; c2.discountPercent = 0; c2.minOrderAmount = 2000; c2.freeShipping = true; c2.active = true;
    models::Coupon c3; c3.code = "VIP20"; c3.description = "20% premium reward discount above Rs. 10,000"; c3.discountPercent = 20; c3.minOrderAmount = 10000; c3.freeShipping = true; c3.active = true;
    state.coupons.pushBack(c1);
    state.coupons.pushBack(c2);
    state.coupons.pushBack(c3);

    // Sample Delivered Order so Buyer can verify Review & Return flows immediately, plus a Placed order for Queue demo
    models::Order o1;
    o1.id = "ORD-1001";
    o1.buyerId = "USR-B1";
    o1.status = "Delivered";
    o1.couponCode = "DARAZ10";
    o1.subtotal = 13050.0;
    o1.discountAmount = 1305.0;
    o1.deliveryFee = 250.0;
    o1.total = 11995.0;
    o1.shippingAddress = "Hostel 4, GIKI Topi";
    o1.createdAt = "2026-11-28 14:20:00";
    o1.updatedAt = "2026-11-30 18:10:00";
    o1.statusHistory = "Placed->Confirmed->Packed->Dispatched->Delivered";
    models::OrderItem oi1;
    oi1.productId = "PRD-101"; oi1.sellerId = "USR-S1"; oi1.productTitle = "Aether ANC Wireless Headphones";
    oi1.quantity = 1; oi1.unitPrice = 13050.0;
    o1.items.pushBack(oi1);
    state.orders.pushBack(o1);

    models::Order o2;
    o2.id = "ORD-1002";
    o2.buyerId = "USR-B1";
    o2.status = "Placed";
    o2.couponCode = "";
    o2.subtotal = 5220.0;
    o2.discountAmount = 0.0;
    o2.deliveryFee = 250.0;
    o2.total = 5470.0;
    o2.shippingAddress = "Academic Block, GIKI Topi";
    o2.createdAt = "2026-12-01 10:15:00";
    o2.updatedAt = "2026-12-01 10:15:00";
    o2.statusHistory = "Placed";
    models::OrderItem oi2;
    oi2.productId = "PRD-106"; oi2.sellerId = "USR-S2"; oi2.productTitle = "Nomad Water-Resistant Laptop Backpack";
    oi2.quantity = 1; oi2.unitPrice = 5220.0;
    o2.items.pushBack(oi2);
    state.orders.pushBack(o2);

    // Sample Review
    models::Review rev;
    rev.id = "REV-1";
    rev.productId = "PRD-101";
    rev.orderId = "ORD-1001";
    rev.buyerId = "USR-B1";
    rev.buyerName = "Ayesha Khan";
    rev.rating = 5;
    rev.comment = "Crystal clear sound and great battery life for studying!";
    rev.createdAt = "2026-11-30 19:00:00";
    state.reviews.pushBack(rev);

    // Sample Conversation
    auto* conv = new models::Conversation();
    conv->id = "CONV-1";
    conv->buyerId = "USR-B1";
    conv->sellerId = "USR-S1";
    conv->productId = "PRD-102";
    conv->reported = false;
    conv->blocked = false;
    models::Message m1{"MSG-1", "CONV-1", "USR-B1", "Ayesha Khan", "Assalam-o-Alaikum, does the Kinetix keyboard support Mac layout?", "2026-12-01 11:00:00"};
    models::Message m2{"MSG-2", "CONV-1", "USR-S1", "Hamza Tariq", "Wa-Alaikum-Assalam! Yes, it includes both Windows and Mac keycaps.", "2026-12-01 11:04:00"};
    conv->messages.append(m1);
    conv->messages.append(m2);
    state.conversations.pushBack(conv);

    // Sample Audit Log
    models::AuditLog al;
    al.id = "AUD-1";
    al.adminId = "USR-A1";
    al.action = "SYSTEM_INIT";
    al.targetId = "PLATFORM";
    al.detail = "Initialized BazaarBridge marketplace policies and verified starter shops.";
    al.timestamp = "2026-12-01 08:30:00";
    state.auditLogs.pushBack(al);
}

bool FileStorage::loadAll(PersistedState& state, int* recordsReadOut) const {
    state.clearOwned();
    state.shops.clear();
    state.categories.clear();
    state.products.clear();
    state.coupons.clear();
    state.orders.clear();
    state.reviews.clear();
    state.reports.clear();
    state.auditLogs.clear();
    state.graphEdges.clear();

    int count = 0;

    // 1. Users
    {
        std::ifstream in(pathFor("users.txt").c_str());
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            auto f = splitPipeFields(line);
            if (f.size() < 10) continue;
            models::UserRole role = models::stringToRole(f[6]);
            bool active = parseBoolSafe(f[7], true);
            if (role == models::UserRole::Buyer) {
                auto* b = new models::Buyer(f[0], f[1], f[2], f[3], f[4], f[5], active, f[8], parseIntSafe(f[9], 0));
                if (f.size() >= 11 && !f[10].empty()) {
                    auto viewed = splitCharRaw(f[10], ',');
                    for (int i = viewed.size() - 1; i >= 0; --i) {
                        if (!viewed[i].empty()) b->recordViewedProduct(viewed[i]);
                    }
                }
                if (f.size() >= 12 && !f[11].empty()) {
                    auto blocked = splitCharRaw(f[11], ',');
                    for (int i = 0; i < blocked.size(); ++i) {
                        if (!blocked[i].empty()) b->blockSeller(blocked[i]);
                    }
                }
                state.users.pushBack(b);
            } else if (role == models::UserRole::Seller) {
                bool verified = f.size() >= 11 ? parseBoolSafe(f[10], true) : true;
                auto* s = new models::Seller(f[0], f[1], f[2], f[3], f[4], f[5], active, f[8], f[9], verified);
                state.users.pushBack(s);
            } else {
                auto* a = new models::Admin(f[0], f[1], f[2], f[3], f[4], f[5], active, f[8], parseIntSafe(f[9], 1));
                state.users.pushBack(a);
            }
            ++count;
        }
    }

    // 2. Shops
    {
        std::ifstream in(pathFor("shops.txt").c_str());
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            auto f = splitPipeFields(line);
            if (f.size() < 7) continue;
            models::Shop s;
            s.id = f[0]; s.sellerId = f[1]; s.name = f[2]; s.description = f[3];
            s.location = f[4]; s.rating = parseDoubleSafe(f[5], 5.0); s.active = parseBoolSafe(f[6], true);
            state.shops.pushBack(s);
            ++count;
        }
    }

    // 3. Categories
    {
        std::ifstream in(pathFor("categories.txt").c_str());
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            auto f = splitPipeFields(line);
            if (f.size() < 3) continue;
            state.categories.pushBack(CategoryRecord{f[0], f[1], f[2]});
            ++count;
        }
    }

    // 4. Products
    {
        std::ifstream in(pathFor("products.txt").c_str());
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            auto f = splitPipeFields(line);
            if (f.size() < 15) continue;
            models::Product p;
            p.id = f[0]; p.sellerId = f[1]; p.shopId = f[2]; p.categoryId = f[3];
            p.title = f[4]; p.description = f[5]; p.condition = f[6];
            p.price = parseDoubleSafe(f[7]); p.discountPercent = parseDoubleSafe(f[8]);
            p.stock = parseIntSafe(f[9]); p.avgRating = parseDoubleSafe(f[10]);
            p.reviewCount = parseIntSafe(f[11]); p.popularity = parseIntSafe(f[12]);
            p.active = parseBoolSafe(f[13], true); p.featured = parseBoolSafe(f[14], false);
            state.products.pushBack(p);
            ++count;
        }
    }

    // 5. Coupons
    {
        std::ifstream in(pathFor("coupons.txt").c_str());
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            auto f = splitPipeFields(line);
            if (f.size() < 6) continue;
            models::Coupon c;
            c.code = f[0]; c.description = f[1];
            c.discountPercent = parseDoubleSafe(f[2]);
            c.minOrderAmount = parseDoubleSafe(f[3]);
            c.freeShipping = parseBoolSafe(f[4], false);
            c.active = parseBoolSafe(f[5], true);
            state.coupons.pushBack(c);
            ++count;
        }
    }

    // 6. Orders
    {
        std::ifstream in(pathFor("orders.txt").c_str());
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            auto f = splitPipeFields(line);
            if (f.size() < 13) continue;
            models::Order o;
            o.id = f[0]; o.buyerId = f[1]; o.status = f[2]; o.couponCode = f[3];
            o.subtotal = parseDoubleSafe(f[4]); o.discountAmount = parseDoubleSafe(f[5]);
            o.deliveryFee = parseDoubleSafe(f[6]); o.total = parseDoubleSafe(f[7]);
            o.shippingAddress = f[8]; o.createdAt = f[9]; o.updatedAt = f[10];
            o.statusHistory = f[11];
            if (!f[12].empty()) {
                auto entries = splitCharRaw(f[12], ';');
                for (int i = 0; i < entries.size(); ++i) {
                    if (entries[i].empty()) continue;
                    auto parts = splitCharRaw(entries[i], ',');
                    if (parts.size() >= 5) {
                        models::OrderItem oi;
                        oi.productId = parts[0];
                        oi.sellerId = parts[1];
                        oi.productTitle = parts[2];
                        oi.quantity = parseIntSafe(parts[3], 1);
                        oi.unitPrice = parseDoubleSafe(parts[4], 0.0);
                        o.items.pushBack(oi);
                    }
                }
            }
            state.orders.pushBack(o);
            ++count;
        }
    }

    // 7. Reviews
    {
        std::ifstream in(pathFor("reviews.txt").c_str());
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            auto f = splitPipeFields(line);
            if (f.size() < 8) continue;
            models::Review r;
            r.id = f[0]; r.productId = f[1]; r.orderId = f[2]; r.buyerId = f[3];
            r.buyerName = f[4]; r.rating = parseIntSafe(f[5], 5); r.comment = f[6]; r.createdAt = f[7];
            state.reviews.pushBack(r);
            ++count;
        }
    }

    // 8. Conversations & Messages
    {
        std::ifstream in(pathFor("conversations.txt").c_str());
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            auto f = splitPipeFields(line);
            if (f.size() >= 2 && f[0] == "CONV" && f.size() >= 7) {
                auto* conv = new models::Conversation();
                conv->id = f[1]; conv->buyerId = f[2]; conv->sellerId = f[3];
                conv->productId = f[4]; conv->reported = parseBoolSafe(f[5]);
                conv->blocked = parseBoolSafe(f[6]);
                state.conversations.pushBack(conv);
                ++count;
            } else if (f.size() >= 7 && f[0] == "MSG") {
                models::Message m;
                m.id = f[1]; m.conversationId = f[2]; m.senderId = f[3];
                m.senderName = f[4]; m.text = f[5]; m.timestamp = f[6];
                for (int i = 0; i < state.conversations.size(); ++i) {
                    if (state.conversations[i]->id == m.conversationId) {
                        state.conversations[i]->messages.append(m);
                        break;
                    }
                }
                ++count;
            }
        }
    }

    // 9. Reports
    {
        std::ifstream in(pathFor("reports.txt").c_str());
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            auto f = splitPipeFields(line);
            if (f.size() < 8) continue;
            models::Report rep;
            rep.id = f[0]; rep.reporterId = f[1]; rep.targetType = f[2]; rep.targetId = f[3];
            rep.reason = f[4]; rep.status = f[5]; rep.resolutionNote = f[6]; rep.createdAt = f[7];
            state.reports.pushBack(rep);
            ++count;
        }
    }

    // 10. Audit Logs
    {
        std::ifstream in(pathFor("audit_logs.txt").c_str());
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            auto f = splitPipeFields(line);
            if (f.size() < 6) continue;
            models::AuditLog al;
            al.id = f[0]; al.adminId = f[1]; al.action = f[2];
            al.targetId = f[3]; al.detail = f[4]; al.timestamp = f[5];
            state.auditLogs.pushBack(al);
            ++count;
        }
    }

    // 11. Carts
    {
        std::ifstream in(pathFor("carts.txt").c_str());
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            auto f = splitPipeFields(line);
            if (f.size() < 2) continue;
            auto* cart = new models::Cart();
            cart->buyerId = f[0];
            if (!f[1].empty()) {
                auto pairs = splitCharRaw(f[1], ';');
                for (int i = 0; i < pairs.size(); ++i) {
                    if (pairs[i].empty()) continue;
                    auto kv = splitCharRaw(pairs[i], ':');
                    if (kv.size() == 2) {
                        cart->setQuantityRaw(kv[0], parseIntSafe(kv[1], 1));
                    }
                }
            }
            state.carts.pushBack(cart);
            ++count;
        }
    }

    // 12. Graph Edges
    {
        std::ifstream in(pathFor("graph_edges.txt").c_str());
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            auto f = splitPipeFields(line);
            if (f.size() < 3) continue;
            state.graphEdges.pushBack(GraphEdgeRecord{f[0], f[1], f[2]});
            ++count;
        }
    }

    if (recordsReadOut) *recordsReadOut = count;
    return true;
}

bool FileStorage::saveAll(const PersistedState& state, int* recordsWrittenOut) const {
    bool ok = true;
    ok &= saveUsers(state.users);
    ok &= saveShops(state.shops);
    ok &= saveCategories(state.categories);
    ok &= saveProducts(state.products);
    ok &= saveCoupons(state.coupons);
    ok &= saveOrders(state.orders);
    ok &= saveReviews(state.reviews);
    ok &= saveConversations(state.conversations);
    ok &= saveReports(state.reports);
    ok &= saveAuditLogs(state.auditLogs);
    ok &= saveCarts(state.carts);
    ok &= saveGraphEdges(state.graphEdges);

    if (recordsWrittenOut) {
        *recordsWrittenOut = state.users.size() + state.shops.size() + state.categories.size() +
            state.products.size() + state.coupons.size() + state.orders.size() +
            state.reviews.size() + state.conversations.size() + state.reports.size() +
            state.auditLogs.size() + state.carts.size() + state.graphEdges.size();
    }
    return ok;
}

bool FileStorage::saveUsers(const dsa::DynamicArray<models::User*>& users) const {
    std::ofstream out(pathFor("users.txt").c_str());
    if (!out.is_open()) return false;
    for (int i = 0; i < users.size(); ++i) {
        models::User* u = users[i];
        out << escapeField(u->id()) << "|"
            << escapeField(u->name()) << "|"
            << escapeField(u->email()) << "|"
            << escapeField(u->passwordHash()) << "|"
            << escapeField(u->recoveryHint()) << "|"
            << escapeField(u->recoveryAnswerHash()) << "|"
            << escapeField(u->roleLabel()) << "|"
            << (u->isActive() ? "1" : "0") << "|"
            << escapeField(u->createdAt()) << "|";

        if (u->role() == models::UserRole::Buyer) {
            auto* b = static_cast<models::Buyer*>(u);
            std::string viewed;
            b->recentlyViewed().traverseForward([&](const std::string& pid) {
                if (!viewed.empty()) viewed += ",";
                viewed += pid;
            });
            std::string blocked;
            for (int j = 0; j < b->blockedSellers().size(); ++j) {
                if (!blocked.empty()) blocked += ",";
                blocked += b->blockedSellers()[j];
            }
            out << b->rewardPoints() << "|" << escapeField(viewed) << "|" << escapeField(blocked);
        } else if (u->role() == models::UserRole::Seller) {
            auto* s = static_cast<models::Seller*>(u);
            out << escapeField(s->shopId()) << "|" << (s->isVerified() ? "1" : "0");
        } else {
            auto* a = static_cast<models::Admin*>(u);
            out << a->clearanceLevel();
        }
        out << "\n";
    }
    return true;
}

bool FileStorage::saveShops(const dsa::DynamicArray<models::Shop>& shops) const {
    std::ofstream out(pathFor("shops.txt").c_str());
    if (!out.is_open()) return false;
    for (int i = 0; i < shops.size(); ++i) {
        const auto& s = shops[i];
        out << escapeField(s.id) << "|" << escapeField(s.sellerId) << "|" << escapeField(s.name) << "|"
            << escapeField(s.description) << "|" << escapeField(s.location) << "|"
            << s.rating << "|" << (s.active ? "1" : "0") << "\n";
    }
    return true;
}

bool FileStorage::saveCategories(const dsa::DynamicArray<CategoryRecord>& categories) const {
    std::ofstream out(pathFor("categories.txt").c_str());
    if (!out.is_open()) return false;
    for (int i = 0; i < categories.size(); ++i) {
        out << escapeField(categories[i].id) << "|"
            << escapeField(categories[i].name) << "|"
            << escapeField(categories[i].parentId) << "\n";
    }
    return true;
}

bool FileStorage::saveProducts(const dsa::DynamicArray<models::Product>& products) const {
    std::ofstream out(pathFor("products.txt").c_str());
    if (!out.is_open()) return false;
    for (int i = 0; i < products.size(); ++i) {
        const auto& p = products[i];
        out << escapeField(p.id) << "|" << escapeField(p.sellerId) << "|" << escapeField(p.shopId) << "|"
            << escapeField(p.categoryId) << "|" << escapeField(p.title) << "|" << escapeField(p.description) << "|"
            << escapeField(p.condition) << "|" << p.price << "|" << p.discountPercent << "|"
            << p.stock << "|" << p.avgRating << "|" << p.reviewCount << "|" << p.popularity << "|"
            << (p.active ? "1" : "0") << "|" << (p.featured ? "1" : "0") << "\n";
    }
    return true;
}

bool FileStorage::saveCoupons(const dsa::DynamicArray<models::Coupon>& coupons) const {
    std::ofstream out(pathFor("coupons.txt").c_str());
    if (!out.is_open()) return false;
    for (int i = 0; i < coupons.size(); ++i) {
        const auto& c = coupons[i];
        out << escapeField(c.code) << "|" << escapeField(c.description) << "|"
            << c.discountPercent << "|" << c.minOrderAmount << "|"
            << (c.freeShipping ? "1" : "0") << "|" << (c.active ? "1" : "0") << "\n";
    }
    return true;
}

bool FileStorage::saveOrders(const dsa::DynamicArray<models::Order>& orders) const {
    std::ofstream out(pathFor("orders.txt").c_str());
    if (!out.is_open()) return false;
    for (int i = 0; i < orders.size(); ++i) {
        const auto& o = orders[i];
        std::ostringstream itemsStr;
        for (int j = 0; j < o.items.size(); ++j) {
            if (j > 0) itemsStr << ";";
            std::string cleanTitle = o.items[j].productTitle;
            for (std::size_t k = 0; k < cleanTitle.size(); ++k) {
                if (cleanTitle[k] == ',' || cleanTitle[k] == ';') cleanTitle[k] = ' ';
            }
            itemsStr << o.items[j].productId << ","
                     << o.items[j].sellerId << ","
                     << cleanTitle << ","
                     << o.items[j].quantity << ","
                     << o.items[j].unitPrice;
        }
        out << escapeField(o.id) << "|" << escapeField(o.buyerId) << "|" << escapeField(o.status) << "|"
            << escapeField(o.couponCode) << "|" << o.subtotal << "|" << o.discountAmount << "|"
            << o.deliveryFee << "|" << o.total << "|" << escapeField(o.shippingAddress) << "|"
            << escapeField(o.createdAt) << "|" << escapeField(o.updatedAt) << "|"
            << escapeField(o.statusHistory) << "|" << escapeField(itemsStr.str()) << "\n";
    }
    return true;
}

bool FileStorage::saveReviews(const dsa::DynamicArray<models::Review>& reviews) const {
    std::ofstream out(pathFor("reviews.txt").c_str());
    if (!out.is_open()) return false;
    for (int i = 0; i < reviews.size(); ++i) {
        const auto& r = reviews[i];
        out << escapeField(r.id) << "|" << escapeField(r.productId) << "|" << escapeField(r.orderId) << "|"
            << escapeField(r.buyerId) << "|" << escapeField(r.buyerName) << "|" << r.rating << "|"
            << escapeField(r.comment) << "|" << escapeField(r.createdAt) << "\n";
    }
    return true;
}

bool FileStorage::saveConversations(const dsa::DynamicArray<models::Conversation*>& conversations) const {
    std::ofstream out(pathFor("conversations.txt").c_str());
    if (!out.is_open()) return false;
    for (int i = 0; i < conversations.size(); ++i) {
        const auto* c = conversations[i];
        out << "CONV|" << escapeField(c->id) << "|" << escapeField(c->buyerId) << "|"
            << escapeField(c->sellerId) << "|" << escapeField(c->productId) << "|"
            << (c->reported ? "1" : "0") << "|" << (c->blocked ? "1" : "0") << "\n";
        c->messages.traverse([&](const models::Message& m) {
            out << "MSG|" << escapeField(m.id) << "|" << escapeField(m.conversationId) << "|"
                << escapeField(m.senderId) << "|" << escapeField(m.senderName) << "|"
                << escapeField(m.text) << "|" << escapeField(m.timestamp) << "\n";
        });
    }
    return true;
}

bool FileStorage::saveReports(const dsa::DynamicArray<models::Report>& reports) const {
    std::ofstream out(pathFor("reports.txt").c_str());
    if (!out.is_open()) return false;
    for (int i = 0; i < reports.size(); ++i) {
        const auto& r = reports[i];
        out << escapeField(r.id) << "|" << escapeField(r.reporterId) << "|" << escapeField(r.targetType) << "|"
            << escapeField(r.targetId) << "|" << escapeField(r.reason) << "|" << escapeField(r.status) << "|"
            << escapeField(r.resolutionNote) << "|" << escapeField(r.createdAt) << "\n";
    }
    return true;
}

bool FileStorage::saveAuditLogs(const dsa::DynamicArray<models::AuditLog>& logs) const {
    std::ofstream out(pathFor("audit_logs.txt").c_str());
    if (!out.is_open()) return false;
    for (int i = 0; i < logs.size(); ++i) {
        const auto& l = logs[i];
        out << escapeField(l.id) << "|" << escapeField(l.adminId) << "|" << escapeField(l.action) << "|"
            << escapeField(l.targetId) << "|" << escapeField(l.detail) << "|" << escapeField(l.timestamp) << "\n";
    }
    return true;
}

bool FileStorage::saveCarts(const dsa::DynamicArray<models::Cart*>& carts) const {
    std::ofstream out(pathFor("carts.txt").c_str());
    if (!out.is_open()) return false;
    for (int i = 0; i < carts.size(); ++i) {
        const auto* c = carts[i];
        std::ostringstream oss;
        for (int j = 0; j < c->items.size(); ++j) {
            if (j > 0) oss << ";";
            oss << c->items[j].productId << ":" << c->items[j].quantity;
        }
        out << escapeField(c->buyerId) << "|" << escapeField(oss.str()) << "\n";
    }
    return true;
}

bool FileStorage::saveGraphEdges(const dsa::DynamicArray<GraphEdgeRecord>& edges) const {
    std::ofstream out(pathFor("graph_edges.txt").c_str());
    if (!out.is_open()) return false;
    for (int i = 0; i < edges.size(); ++i) {
        out << escapeField(edges[i].fromId) << "|"
            << escapeField(edges[i].toId) << "|"
            << escapeField(edges[i].relation) << "\n";
    }
    return true;
}

} // namespace backend
} // namespace bb
