#include "cephyr/server.h"

#include <cstdlib>
#include <csignal>
#include <iostream>

namespace {

std::unique_ptr<cephyr::Server> g_server;

void handle_signal(int) {
    if (g_server) {
        std::cout << "\nShutting down..." << std::endl;
        g_server->stop();
    }
}

void print_usage(const char* prog) {
    std::cerr << "Usage: " << prog
              << " [port=" << 8080 << "]"
              << " [reactors=" << 4 << "]"
              << " [workers=" << 4 << "]"
              << std::endl;
}

} // anonymous namespace

int main(int argc, char* argv[]) {
    uint16_t port = 8080;
    int num_reactors = 4;
    int num_workers = 4;

    if (argc > 1) port = static_cast<uint16_t>(std::atoi(argv[1]));
    if (argc > 2) num_reactors = std::atoi(argv[2]);
    if (argc > 3) num_workers = std::atoi(argv[3]);
    if (argc > 4) { print_usage(argv[0]); return 1; }

    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);

    g_server = std::make_unique<cephyr::Server>("0.0.0.0", port, num_reactors, num_workers);
    g_server->run();

    return 0;
}
