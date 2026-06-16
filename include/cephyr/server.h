#ifndef CEPHYR_SERVER_H
#define CEPHYR_SERVER_H

#include <memory>
#include <string>
#include <atomic>

namespace cephyr {

class ThreadPool;
class Acceptor;

/// Top-level server: ties together the acceptor, reactors, and workers.
class Server {
public:
    /// @param host        Bind address (e.g. "0.0.0.0").
    /// @param port        Bind port.
    /// @param num_reactors Number of reactor threads.
    /// @param num_workers  Number of worker threads.
    Server(std::string host, uint16_t port, int num_reactors, int num_workers);
    ~Server();

    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;

    /// Start all threads and begin accepting. Blocks until stop() is called.
    void run();

    /// Signal graceful shutdown.
    void stop();

private:
    std::string host_;
    uint16_t port_;
    std::unique_ptr<ThreadPool> pool_;
    std::unique_ptr<Acceptor> acceptor_;
    std::atomic<bool> running_{false};
};

} // namespace cephyr

#endif // CEPHYR_SERVER_H
