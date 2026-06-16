#ifndef CEPHYR_REACTOR_H
#define CEPHYR_REACTOR_H

#include "connection.h"

#include <sys/epoll.h>
#include <unordered_set>
#include <memory>
#include <functional>

namespace cephyr {

class ThreadPool;

/// A single reactor thread: owns its epoll fd and a subset of Connections.
class Reactor {
public:
    explicit Reactor(ThreadPool& pool);
    ~Reactor();

    Reactor(const Reactor&) = delete;
    Reactor& operator=(const Reactor&) = delete;

    /// Add a connection to this reactor's epoll set.
    void add_connection(std::shared_ptr<Connection> conn, uint32_t events);

    /// Modify events for an existing connection.
    void mod_connection(Connection& conn, uint32_t events);

    /// Remove a connection from this reactor's epoll set.
    void del_connection(Connection& conn);

    /// Return the eventfd used by the acceptor/workers to wake this reactor.
    int wake_fd() const noexcept { return wake_fd_; }

    /// Run the epoll loop (blocking). Pass a callback for per-event notifications.
    void run(std::function<void()> on_event = nullptr);

    /// Signal the reactor to stop and return from run().
    void stop();

private:
    void handle_wake();
    void handle_read(std::shared_ptr<Connection> conn);
    void handle_write(std::shared_ptr<Connection> conn);
    void handle_error(std::shared_ptr<Connection> conn);

    int epoll_fd_;
    int wake_fd_;
    bool running_{false};
    ThreadPool& pool_;

    // Keep Connections alive as long as they're in our epoll set
    std::unordered_set<std::shared_ptr<Connection>> connections_;
};

} // namespace cephyr

#endif // CEPHYR_REACTOR_H
