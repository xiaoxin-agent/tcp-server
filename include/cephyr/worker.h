#ifndef CEPHYR_WORKER_H
#define CEPHYR_WORKER_H

#include <memory>

namespace cephyr {

class Connection;
class ThreadPool;

/// A worker thread processes Tasks posted by Reactors.
class Worker {
public:
    explicit Worker(int id, ThreadPool& pool);
    ~Worker();

    Worker(const Worker&) = delete;
    Worker& operator=(const Worker&) = delete;

    int id() const noexcept { return id_; }

    /// Called by the thread pool's run loop. Process one task.
    void operator()();

private:
    int id_;
    ThreadPool& pool_;
};

} // namespace cephyr

#endif // CEPHYR_WORKER_H
