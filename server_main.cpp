#include "backend/HttpServer.h"
#include "backend/MarketplaceEngine.h"
#include <cstdlib>
#include <iostream>

int main(int argc, char* argv[]) {
    int port = 8080;
    if (argc >= 2) {
        int parsed = std::atoi(argv[1]);
        if (parsed > 0) port = parsed;
    }

    bb::backend::MarketplaceEngine engine("data");
    engine.initialize(true);

    bb::backend::HttpServer server(engine, "frontend", port);
    return server.run();
}
