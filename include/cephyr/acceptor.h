#ifndef CEPHYR_ACCEPTOR_H
#define CEPHYR_ACCEPTOR_H

#include <memory>
#include <string>
#include <atomic>

namespace cephyr {

class ThreadPool;

/// Dedicated thread that accepts new connections and distributes them round-robin to reactors.
class Acceptor {
public:
    Acceptor(ThreadPool& pool, const std::string& host, uint16_t port);
    ~Acceptor();

    Acceptor(const Acceptor&) = delete;
    Acceptor& operator=(const Acceptor&) = delete;

    /// Bind and listen.
    void listen(int backlog = 4096);

    /// Run the accept loop (blocking).
    void run();

    /// Signal the loop to stop.
    void stop();

private:
    ThreadPool& pool_;
    std::string host_;
    uint16_t port_;
    int listen_fd_{-1};
    int wake_fd_{-1};
    std::atomic<int> next_reactor_{0};
};

} // namespace cephyr

#endif // CEPHYR_ACCEPTOR_H
