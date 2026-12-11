CXX = g++
CXXFLAGS = -std=gnu++14 -O2 -Wall -Wextra

CORE_SRCS = backend/FileStorage.cpp backend/MarketplaceEngine.cpp

all: server cli tests

server: server_main.cpp $(CORE_SRCS) backend/HttpServer.cpp
	$(CXX) $(CXXFLAGS) $^ -lws2_32 -o build/bazaarbridge_server.exe

cli: cli_main.cpp $(CORE_SRCS)
	$(CXX) $(CXXFLAGS) $^ -o build/bazaarbridge_cli.exe

tests: tests/test_main.cpp $(CORE_SRCS)
	$(CXX) $(CXXFLAGS) $^ -o build/bazaarbridge_tests.exe

test: tests
	build/bazaarbridge_tests.exe

clean:
	if exist build rmdir /s /q build
