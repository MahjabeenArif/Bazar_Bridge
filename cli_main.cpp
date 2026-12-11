#include "backend/JsonUtil.h"
#include "backend/MarketplaceEngine.h"
#include <iostream>
#include <limits>
#include <string>

using namespace bb::backend;

namespace {

std::string readLine(const std::string& prompt) {
    std::cout << prompt;
    std::string line;
    std::getline(std::cin, line);
    return line;
}

int readInt(const std::string& prompt) {
    while (true) {
        std::string line = readLine(prompt);
        if (line.empty()) return 0;
        char* endPtr = nullptr;
        long val = std::strtol(line.c_str(), &endPtr, 10);
        if (endPtr != line.c_str()) return static_cast<int>(val);
        std::cout << "Please enter a valid number.\n";
    }
}

void printResult(const ApiResult& r) {
    std::cout << (r.ok ? "[OK] " : "[ERR] ") << r.message << "\n";
}

} // namespace

int main() {
    MarketplaceEngine engine("data");
    engine.initialize(true);

    std::string token;
    std::string role;
    std::string userName;

    std::cout << "====================================================\n";
    std::cout << "  BAZAARBRIDGE (C++14 Terminal Marketplace & DSA)\n";
    std::cout << "====================================================\n";
    std::cout << "Demo accounts:\n"
              << "  Buyer : buyer@bazaar.pk  / buyer123\n"
              << "  Seller: seller@bazaar.pk / seller123\n"
              << "  Admin : admin@bazaar.pk  / admin123\n\n";

    while (true) {
        std::cout << "\n--- MENU (" << (token.empty() ? "Guest" : userName + " [" + role + "]") << ") ---\n"
                  << "1. Sign In\n"
                  << "2. Register Account\n"
                  << "3. Browse / Search / Sort Catalogue\n"
                  << "4. View Product Details & Related Graph (BFS/DFS)\n"
                  << "5. Rotate Featured Banner (Circular Linked List)\n"
                  << "6. Add Item to Cart (Buyer)\n"
                  << "7. Undo Last Cart Action (ArrayStack + LinkedStack)\n"
                  << "8. Checkout Cart (Buyer)\n"
                  << "9. View Orders & Process Next Queue Order (FIFO)\n"
                  << "10. DSA Telemetry Snapshot\n"
                  << "0. Exit\n";

        int choice = readInt("Select option: ");
        if (choice == 0) break;

        if (choice == 1) {
            std::string email = readLine("Email: ");
            std::string pw = readLine("Password: ");
            ApiResult res = engine.login(email, pw);
            printResult(res);
            if (res.ok) {
                bb::dsa::HashTable<std::string> map(17);
                parseFlatJsonObject(res.dataJson, map);
                token = getJsonField(map, "token");
                bb::dsa::HashTable<std::string> umap(17);
                parseFlatJsonObject(getJsonField(map, "user"), umap);
                role = getJsonField(umap, "role");
                userName = getJsonField(umap, "name");
            }
        } else if (choice == 2) {
            std::string name = readLine("Full Name: ");
            std::string email = readLine("Email: ");
            std::string pw = readLine("Password: ");
            std::string r = readLine("Role (buyer/seller): ");
            std::string shop = (r == "seller") ? readLine("Shop Name: ") : "";
            ApiResult res = engine.registerUser(name, email, pw, r, "Favorite city?", "topi", shop);
            printResult(res);
        } else if (choice == 3) {
            std::string q = readLine("Search query (blank for all, or PRD-101 for O(1) Hash): ");
            std::string algo = readLine("Sort algorithm (merge/insertion/bubble): ");
            std::string field = readLine("Sort by (price/rating/popularity): ");
            std::string order = readLine("Order (asc/desc): ");
            ApiResult res = engine.getCatalogue(q, "auto", "", field, order, algo);
            printResult(res);
            std::cout << res.dataJson << "\n";
        } else if (choice == 4) {
            std::string pid = readLine("Product ID (e.g. PRD-101): ");
            std::string gAlgo = readLine("Graph traversal (bfs/dfs): ");
            ApiResult res = engine.getProductDetails(pid, token, gAlgo);
            printResult(res);
            std::cout << res.dataJson << "\n";
        } else if (choice == 5) {
            ApiResult res = engine.rotateFeaturedProduct();
            printResult(res);
            std::cout << res.dataJson << "\n";
        } else if (choice == 6) {
            std::string pid = readLine("Product ID: ");
            int qty = readInt("Quantity to add: ");
            ApiResult res = engine.addToCart(token, pid, qty);
            printResult(res);
            if (res.ok) std::cout << res.dataJson << "\n";
        } else if (choice == 7) {
            ApiResult res = engine.undoCartAction(token);
            printResult(res);
            if (res.ok) std::cout << res.dataJson << "\n";
        } else if (choice == 8) {
            std::string addr = readLine("Shipping Address: ");
            std::string coupon = readLine("Coupon Code (DARAZ10 / FREE50 / VIP20 or blank): ");
            ApiResult res = engine.checkout(token, addr, coupon);
            printResult(res);
            if (res.ok) std::cout << res.dataJson << "\n";
        } else if (choice == 9) {
            ApiResult listRes = engine.getOrders(token);
            printResult(listRes);
            std::cout << listRes.dataJson << "\n";
            if (role == "seller" || role == "admin") {
                std::string ans = readLine("Process next Placed order in FIFO queue? (y/n): ");
                if (ans == "y" || ans == "Y") {
                    printResult(engine.processNextOrderInQueue(token));
                }
            }
        } else if (choice == 10) {
            ApiResult snap = engine.getDsaSnapshot(token, "PRD-101");
            printResult(snap);
            std::cout << snap.dataJson << "\n";
        }
    }

    std::cout << "Goodbye!\n";
    return 0;
}
