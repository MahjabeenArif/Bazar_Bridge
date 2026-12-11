#ifndef BAZAARBRIDGE_HTTP_SERVER_H
#define BAZAARBRIDGE_HTTP_SERVER_H

#include "MarketplaceEngine.h"
#include "../dsa/HashTable.h"
#include <string>

namespace bb {
namespace backend {

struct HttpRequest {
    std::string method;
    std::string path;
    std::string rawQuery;
    dsa::HashTable<std::string> queryParams;
    dsa::HashTable<std::string> headers;
    std::string body;

    HttpRequest() : queryParams(17), headers(17) {}
};

class HttpServer {
private:
    MarketplaceEngine& engine_;
    std::string frontendDir_;
    int port_;

    ApiResult routeApi(const HttpRequest& req);
    bool serveStaticFile(const std::string& reqPath, std::string& contentOut, std::string& mimeOut) const;
    std::string extractToken(const HttpRequest& req) const;

public:
    HttpServer(MarketplaceEngine& engine, const std::string& frontendDir, int port = 8080);
    int run();
};

} // namespace backend
} // namespace bb

#endif // BAZAARBRIDGE_HTTP_SERVER_H
