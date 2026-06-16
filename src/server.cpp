#include "cephyr/server.h"
#include "cephyr/thread_pool.h"
#include "cephyr/acceptor.h"

#include <iostream>
#include <thread>

namespace cephyr {

Server::Server(std::string host, uint16_t port, int num_reactors, int num_workers)
    : host_(std::move(host))
    , port_(port)
    , pool_(std::make_unique<ThreadPool>(num_reactors, num_workers))
    , acceptor_(std::make_unique<Acceptor>(*pool_, host_, port_))
{}

Server::~Server() {
    stop();
}

void Server::run() {
    running_ = true;

    acceptor_->listen();
    pool_->start();

    std::cout << "Cephyr server starting: "
              << pool_->num_reactors() << " reactors, "
              << pool_->num_workers() << " workers"
              << std::endl;

    // Run acceptor on the main thread
    acceptor_->run();
}

void Server::stop() {
    if (!running_.exchange(false)) return;
    acceptor_->stop();
    pool_->stop();
}

} // namespace cephyr
