#include "HttpServer.h"
#include "JsonUtil.h"
#include "SecurityUtil.h"
#include "../dsa/SearchingAlgorithms.h"

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>

namespace bb {
namespace backend {

namespace {

std::string urlDecode(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '+') {
            out += ' ';
        } else if (s[i] == '%' && i + 2 < s.size()) {
            int val = 0;
            std::istringstream iss(s.substr(i + 1, 2));
            if (iss >> std::hex >> val) {
                out += static_cast<char>(val);
                i += 2;
            } else {
                out += s[i];
            }
        } else {
            out += s[i];
        }
    }
    return out;
}

void parseQueryString(const std::string& q, dsa::HashTable<std::string>& out) {
    if (q.empty()) return;
    auto pairs = splitCharRaw(q, '&');
    for (int i = 0; i < pairs.size(); ++i) {
        if (pairs[i].empty()) continue;
        std::size_t eq = pairs[i].find('=');
        if (eq == std::string::npos) {
            out.put(urlDecode(pairs[i]), "");
        } else {
            out.put(urlDecode(pairs[i].substr(0, eq)), urlDecode(pairs[i].substr(eq + 1)));
        }
    }
}

bool parseHttpRequest(const std::string& raw, HttpRequest& req) {
    std::size_t headerEnd = raw.find("\r\n\r\n");
    if (headerEnd == std::string::npos) return false;

    std::string head = raw.substr(0, headerEnd);
    req.body = raw.substr(headerEnd + 4);

    std::istringstream iss(head);
    std::string requestLine;
    if (!std::getline(iss, requestLine)) return false;
    if (!requestLine.empty() && requestLine[requestLine.size() - 1] == '\r') {
        requestLine.pop_back();
    }

    std::istringstream rls(requestLine);
    std::string target;
    rls >> req.method >> target;
    if (req.method.empty() || target.empty()) return false;

    std::size_t qPos = target.find('?');
    if (qPos != std::string::npos) {
        req.path = target.substr(0, qPos);
        req.rawQuery = target.substr(qPos + 1);
        parseQueryString(req.rawQuery, req.queryParams);
    } else {
        req.path = target;
    }

    std::string line;
    while (std::getline(iss, line)) {
        if (!line.empty() && line[line.size() - 1] == '\r') line.pop_back();
        std::size_t colon = line.find(':');
        if (colon != std::string::npos) {
            std::string k = dsa::toLowerCopy(trimWhitespace(line.substr(0, colon)));
            std::string v = trimWhitespace(line.substr(colon + 1));
            req.headers.put(k, v);
        }
    }
    return true;
}

std::string httpStatusText(int code) {
    switch (code) {
        case 200: return "OK";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 409: return "Conflict";
        default: return "Internal Server Error";
    }
}

void sendAll(SOCKET sock, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
        int n = send(sock, data.data() + sent, static_cast<int>(data.size() - sent), 0);
        if (n <= 0) break;
        sent += static_cast<std::size_t>(n);
    }
}

} // namespace

HttpServer::HttpServer(MarketplaceEngine& engine, const std::string& frontendDir, int port)
    : engine_(engine), frontendDir_(frontendDir), port_(port) {}

std::string HttpServer::extractToken(const HttpRequest& req) const {
    std::string* auth = req.headers.find("authorization");
    if (auth && auth->rfind("Bearer ", 0) == 0) {
        return trimWhitespace(auth->substr(7));
    }
    std::string* custom = req.headers.find("x-auth-token");
    if (custom) return trimWhitespace(*custom);
    return "";
}

bool HttpServer::serveStaticFile(const std::string& reqPath, std::string& contentOut, std::string& mimeOut) const {
    std::string rel = (reqPath == "/" || reqPath.empty()) ? "/index.html" : reqPath;
    if (rel.find("..") != std::string::npos) return false;

    std::string fullPath = frontendDir_ + rel;
    std::ifstream in(fullPath.c_str(), std::ios::binary);
    if (!in.is_open()) return false;

    std::ostringstream oss;
    oss << in.rdbuf();
    contentOut = oss.str();

    if (rel.size() >= 5 && rel.substr(rel.size() - 5) == ".html") mimeOut = "text/html; charset=utf-8";
    else if (rel.size() >= 4 && rel.substr(rel.size() - 4) == ".css") mimeOut = "text/css; charset=utf-8";
    else if (rel.size() >= 3 && rel.substr(rel.size() - 3) == ".js") mimeOut = "application/javascript; charset=utf-8";
    else if (rel.size() >= 4 && rel.substr(rel.size() - 4) == ".svg") mimeOut = "image/svg+xml";
    else mimeOut = "text/plain; charset=utf-8";
    return true;
}

ApiResult HttpServer::routeApi(const HttpRequest& req) {
    std::string token = extractToken(req);
    dsa::HashTable<std::string> bodyMap(31);
    if (!req.body.empty()) {
        parseFlatJsonObject(req.body, bodyMap);
    }

    auto qp = [&](const std::string& k, const std::string& def = "") -> std::string {
        std::string* v = req.queryParams.find(k);
        return v ? *v : def;
    };

    if (req.method == "GET" && req.path == "/api/health") {
        return ApiResult::success("BazaarBridge C++ Server Running", "{\"engine\":\"C++14\",\"status\":\"ok\"}");
    }
    if (req.method == "POST" && req.path == "/api/auth/register") {
        return engine_.registerUser(
            getJsonField(bodyMap, "name"),
            getJsonField(bodyMap, "email"),
            getJsonField(bodyMap, "password"),
            getJsonField(bodyMap, "role", "buyer"),
            getJsonField(bodyMap, "recoveryHint"),
            getJsonField(bodyMap, "recoveryAnswer"),
            getJsonField(bodyMap, "shopName"));
    }
    if (req.method == "POST" && req.path == "/api/auth/login") {
        return engine_.login(getJsonField(bodyMap, "email"), getJsonField(bodyMap, "password"));
    }
    if (req.method == "POST" && req.path == "/api/auth/recover") {
        return engine_.recoverPassword(
            getJsonField(bodyMap, "email"),
            getJsonField(bodyMap, "recoveryAnswer"),
            getJsonField(bodyMap, "newPassword"));
    }
    if (req.method == "POST" && req.path == "/api/auth/logout") {
        return engine_.logout(token);
    }
    if (req.method == "GET" && req.path == "/api/auth/me") {
        return engine_.getCurrentUser(token);
    }
    if (req.method == "GET" && req.path == "/api/categories") {
        return engine_.getCategories();
    }
    if (req.method == "GET" && req.path == "/api/products") {
        return engine_.getCatalogue(
            qp("q"), qp("mode", "auto"), qp("categoryId"),
            qp("sortBy", "popularity"), qp("sortOrder", "desc"), qp("sortAlgo", "merge"),
            qp("includeInactive") == "1");
    }
    if (req.method == "GET" && req.path == "/api/product") {
        return engine_.getProductDetails(qp("id"), token, qp("graphAlgo", "bfs"));
    }
    if (req.method == "POST" && req.path == "/api/featured/rotate") {
        return engine_.rotateFeaturedProduct();
    }
    if (req.method == "GET" && req.path == "/api/recent") {
        return engine_.getRecentlyViewed(token);
    }
    if (req.method == "GET" && req.path == "/api/coupons") {
        return engine_.getCoupons();
    }

    // Seller
    if (req.method == "GET" && req.path == "/api/seller/dashboard") {
        return engine_.getSellerDashboard(token);
    }
    if (req.method == "POST" && req.path == "/api/seller/shop") {
        return engine_.updateShopProfile(
            token,
            getJsonField(bodyMap, "name"),
            getJsonField(bodyMap, "description"),
            getJsonField(bodyMap, "location"));
    }
    if (req.method == "POST" && req.path == "/api/seller/products") {
        return engine_.createProduct(
            token,
            getJsonField(bodyMap, "categoryId"),
            getJsonField(bodyMap, "title"),
            getJsonField(bodyMap, "description"),
            getJsonField(bodyMap, "condition", "New"),
            std::atof(getJsonField(bodyMap, "price", "0").c_str()),
            std::atof(getJsonField(bodyMap, "discountPercent", "0").c_str()),
            std::atoi(getJsonField(bodyMap, "stock", "0").c_str()),
            getJsonField(bodyMap, "featured") == "true");
    }
    if (req.method == "POST" && req.path == "/api/seller/products/update") {
        return engine_.updateProduct(
            token,
            getJsonField(bodyMap, "id"),
            getJsonField(bodyMap, "title"),
            getJsonField(bodyMap, "description"),
            std::atof(getJsonField(bodyMap, "price", "0").c_str()),
            std::atof(getJsonField(bodyMap, "discountPercent", "0").c_str()),
            std::atoi(getJsonField(bodyMap, "stock", "0").c_str()),
            getJsonField(bodyMap, "active", "true") != "false");
    }

    // Cart & Checkout
    if (req.method == "GET" && req.path == "/api/cart") {
        return engine_.getCart(token, qp("coupon"));
    }
    if (req.method == "POST" && req.path == "/api/cart/add") {
        return engine_.addToCart(
            token,
            getJsonField(bodyMap, "productId"),
            std::atoi(getJsonField(bodyMap, "quantity", "1").c_str()));
    }
    if (req.method == "POST" && req.path == "/api/cart/set") {
        return engine_.setCartQuantity(
            token,
            getJsonField(bodyMap, "productId"),
            std::atoi(getJsonField(bodyMap, "quantity", "0").c_str()));
    }
    if (req.method == "POST" && req.path == "/api/cart/undo") {
        return engine_.undoCartAction(token);
    }
    if (req.method == "POST" && req.path == "/api/checkout") {
        return engine_.checkout(
            token,
            getJsonField(bodyMap, "shippingAddress"),
            getJsonField(bodyMap, "couponCode"));
    }

    // Orders & Reviews
    if (req.method == "GET" && req.path == "/api/orders") {
        return engine_.getOrders(token);
    }
    if (req.method == "POST" && req.path == "/api/orders/process-next") {
        return engine_.processNextOrderInQueue(token);
    }
    if (req.method == "POST" && req.path == "/api/orders/status") {
        return engine_.updateOrderStatus(
            token,
            getJsonField(bodyMap, "orderId"),
            getJsonField(bodyMap, "status"));
    }
    if (req.method == "POST" && req.path == "/api/orders/return") {
        return engine_.requestOrderReturn(
            token,
            getJsonField(bodyMap, "orderId"),
            getJsonField(bodyMap, "reason"));
    }
    if (req.method == "POST" && req.path == "/api/reviews") {
        return engine_.submitReview(
            token,
            getJsonField(bodyMap, "orderId"),
            getJsonField(bodyMap, "productId"),
            std::atoi(getJsonField(bodyMap, "rating", "5").c_str()),
            getJsonField(bodyMap, "comment"));
    }
    if (req.method == "POST" && req.path == "/api/rewards/spin") {
        return engine_.spinLuckyDraw(token);
    }

    // Chat
    if (req.method == "GET" && req.path == "/api/chats") {
        return engine_.getConversations(token);
    }
    if (req.method == "POST" && req.path == "/api/chats/start") {
        return engine_.startConversation(
            token,
            getJsonField(bodyMap, "productId"),
            getJsonField(bodyMap, "message"));
    }
    if (req.method == "POST" && req.path == "/api/chats/send") {
        return engine_.sendMessage(
            token,
            getJsonField(bodyMap, "conversationId"),
            getJsonField(bodyMap, "text"));
    }
    if (req.method == "POST" && req.path == "/api/chats/report") {
        return engine_.reportConversation(
            token,
            getJsonField(bodyMap, "conversationId"),
            getJsonField(bodyMap, "reason"));
    }

    // Reports & Admin
    if (req.method == "POST" && req.path == "/api/reports") {
        return engine_.submitReport(
            token,
            getJsonField(bodyMap, "targetType", "product"),
            getJsonField(bodyMap, "targetId"),
            getJsonField(bodyMap, "reason"));
    }
    if (req.method == "GET" && req.path == "/api/admin/dashboard") {
        return engine_.getAdminDashboard(token);
    }
    if (req.method == "POST" && req.path == "/api/admin/reports/resolve") {
        return engine_.resolveReport(
            token,
            getJsonField(bodyMap, "reportId"),
            getJsonField(bodyMap, "decision"),
            getJsonField(bodyMap, "note"));
    }
    if (req.method == "POST" && req.path == "/api/admin/users/toggle") {
        return engine_.toggleUserActive(token, getJsonField(bodyMap, "userId"));
    }

    // DSA Inspector
    if (req.method == "GET" && req.path == "/api/dsa/snapshot") {
        return engine_.getDsaSnapshot(token, qp("productId", "PRD-101"));
    }

    return ApiResult::error(404, "API endpoint not found: " + req.path);
}

int HttpServer::run() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "WSAStartup failed.\n";
        return 1;
    }

    SOCKET listenSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSock == INVALID_SOCKET) {
        std::cerr << "Failed to create socket.\n";
        WSACleanup();
        return 1;
    }

    int opt = 1;
    setsockopt(listenSock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(static_cast<u_short>(port_));

    if (bind(listenSock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "Bind failed on port " << port_ << ".\n";
        closesocket(listenSock);
        WSACleanup();
        return 1;
    }

    if (listen(listenSock, SOMAXCONN) == SOCKET_ERROR) {
        std::cerr << "Listen failed.\n";
        closesocket(listenSock);
        WSACleanup();
        return 1;
    }

    std::cout << "====================================================\n";
    std::cout << " BazaarBridge C++ Marketplace Server\n";
    std::cout << " Open in browser: http://127.0.0.1:" << port_ << "\n";
    std::cout << " Press Ctrl+C to stop.\n";
    std::cout << "====================================================\n";

    while (true) {
        SOCKET client = accept(listenSock, nullptr, nullptr);
        if (client == INVALID_SOCKET) continue;

        std::string raw;
        char buf[4096];
        std::size_t contentLength = 0;
        std::size_t headerEnd = std::string::npos;

        while (true) {
            int n = recv(client, buf, sizeof(buf), 0);
            if (n <= 0) break;
            raw.append(buf, n);

            if (headerEnd == std::string::npos) {
                headerEnd = raw.find("\r\n\r\n");
                if (headerEnd != std::string::npos) {
                    std::string headLower = dsa::toLowerCopy(raw.substr(0, headerEnd));
                    std::size_t clPos = headLower.find("content-length:");
                    if (clPos != std::string::npos) {
                        std::size_t lineEnd = headLower.find("\r\n", clPos);
                        std::string clStr = trimWhitespace(headLower.substr(clPos + 15, lineEnd - (clPos + 15)));
                        contentLength = static_cast<std::size_t>(std::atoi(clStr.c_str()));
                    }
                }
            }
            if (headerEnd != std::string::npos) {
                std::size_t bodyRead = raw.size() - (headerEnd + 4);
                if (bodyRead >= contentLength) break;
            }
            if (raw.size() > 1048576) break;
        }

        HttpRequest req;
        std::ostringstream resp;
        if (!parseHttpRequest(raw, req)) {
            std::string body = "{\"ok\":false,\"message\":\"Malformed HTTP request\"}";
            resp << "HTTP/1.1 400 Bad Request\r\nContent-Type: application/json\r\nContent-Length: "
                 << body.size() << "\r\nConnection: close\r\n\r\n" << body;
        } else if (req.method == "OPTIONS") {
            resp << "HTTP/1.1 200 OK\r\nAccess-Control-Allow-Origin: *\r\n"
                 << "Access-Control-Allow-Headers: Content-Type, Authorization, X-Auth-Token\r\n"
                 << "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
                 << "Content-Length: 0\r\nConnection: close\r\n\r\n";
        } else if (req.path.rfind("/api/", 0) == 0) {
            ApiResult r = routeApi(req);
            std::ostringstream body;
            body << "{"
                 << "\"ok\":" << (r.ok ? "true" : "false") << ","
                 << "\"message\":" << jsonStr(r.message) << ","
                 << "\"data\":" << r.dataJson
                 << "}";
            std::string bodyStr = body.str();
            resp << "HTTP/1.1 " << r.statusCode << " " << httpStatusText(r.statusCode) << "\r\n"
                 << "Content-Type: application/json; charset=utf-8\r\n"
                 << "Access-Control-Allow-Origin: *\r\n"
                 << "Cache-Control: no-store\r\n"
                 << "Content-Length: " << bodyStr.size() << "\r\n"
                 << "Connection: close\r\n\r\n"
                 << bodyStr;
        } else {
            std::string content, mime;
            if (serveStaticFile(req.path, content, mime)) {
                resp << "HTTP/1.1 200 OK\r\n"
                     << "Content-Type: " << mime << "\r\n"
                     << "Cache-Control: no-store\r\n"
                     << "Content-Length: " << content.size() << "\r\n"
                     << "Connection: close\r\n\r\n"
                     << content;
            } else {
                std::string notFound = "404 Not Found";
                resp << "HTTP/1.1 404 Not Found\r\nContent-Type: text/plain\r\nContent-Length: "
                     << notFound.size() << "\r\nConnection: close\r\n\r\n" << notFound;
            }
        }

        sendAll(client, resp.str());
        closesocket(client);
    }

    closesocket(listenSock);
    WSACleanup();
    return 0;
}

} // namespace backend
} // namespace bb
