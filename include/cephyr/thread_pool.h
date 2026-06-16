#ifndef CEPHYR_THREAD_POOL_H
#define CEPHYR_THREAD_POOL_H

#include <memory>
#include <vector>
#include <thread>
#include <functional>
#include <atomic>

namespace cephyr {

class Reactor;
class Worker;
class Connection;

/// A task posted from a Reactor to be picked up by a Worker.
struct Task {
    std::shared_ptr<Connection> conn;
    /// The reactor that owns this connection (needed to signal back).
    Reactor* reactor;
};

/// Manages the reactor threads, worker threads, and the shared task queue.
class ThreadPool {
public:
    /// @param num_reactors Number of reactor threads.
    /// @param num_workers  Number of worker threads.
    ThreadPool(int num_reactors, int num_workers);
    ~ThreadPool();

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    /// Start all threads.
    void start();

    /// Graceful shutdown.
    void stop();

    /// Post a task to the worker queue (thread-safe).
    void post_task(Task task);

    /// Try to pop a task (blocking). Called by workers.
    Task pop_task();

    /// Get a reactor by index (round-robin for the acceptor).
    Reactor& reactor(int index);

    int num_reactors() const noexcept { return num_reactors_; }
    int num_workers() const noexcept { return num_workers_; }

private:
    int num_reactors_;
    int num_workers_;

    std::vector<std::unique_ptr<Reactor>> reactors_;
    std::vector<std::unique_ptr<Worker>> workers_;
    std::vector<std::thread> reactor_threads_;
    std::vector<std::thread> worker_threads_;

    // Task queue (bounded for producer-consumer)
    // Using a simple mutex+queue for now — can be replaced with lock-free queue later.
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace cephyr

#endif // CEPHYR_THREAD_POOL_H
