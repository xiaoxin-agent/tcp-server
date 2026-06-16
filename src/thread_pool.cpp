#include "cephyr/thread_pool.h"
#include "cephyr/reactor.h"
#include "cephyr/worker.h"

#include <condition_variable>
#include <mutex>
#include <queue>

namespace cephyr {

struct ThreadPool::Impl {
    std::mutex mtx;
    std::condition_variable cv;
    std::queue<Task> queue;
    bool stopping{false};
};

ThreadPool::ThreadPool(int num_reactors, int num_workers)
    : num_reactors_(num_reactors)
    , num_workers_(num_workers)
    , impl_(std::make_unique<Impl>())
{
    reactors_.reserve(num_reactors_);
    for (int i = 0; i < num_reactors_; ++i) {
        reactors_.push_back(std::make_unique<Reactor>(*this));
    }

    workers_.reserve(num_workers_);
    for (int i = 0; i < num_workers_; ++i) {
        workers_.push_back(std::make_unique<Worker>(i, *this));
    }
}

ThreadPool::~ThreadPool() {
    stop();
}

void ThreadPool::start() {
    for (auto& r : reactors_) {
        reactor_threads_.emplace_back([r_ptr = r.get()]() {
            r_ptr->run();
        });
    }

    for (auto& w : workers_) {
        worker_threads_.emplace_back([w_ptr = w.get()]() {
            (*w_ptr)();
        });
    }
}

void ThreadPool::stop() {
    {
        std::lock_guard<std::mutex> lock(impl_->mtx);
        impl_->stopping = true;
    }
    impl_->cv.notify_all();

    // Push sentinel tasks to unblock all workers
    for (int i = 0; i < num_workers_; ++i) {
        post_task(Task{nullptr, nullptr});
    }

    for (auto& t : reactor_threads_) {
        if (t.joinable()) t.join();
    }
    for (auto& t : worker_threads_) {
        if (t.joinable()) t.join();
    }
}

void ThreadPool::post_task(Task task) {
    {
        std::lock_guard<std::mutex> lock(impl_->mtx);
        if (impl_->stopping) return;
        impl_->queue.push(std::move(task));
    }
    impl_->cv.notify_one();
}

auto ThreadPool::pop_task() -> Task {
    std::unique_lock<std::mutex> lock(impl_->mtx);
    impl_->cv.wait(lock, [this]() {
        return !impl_->queue.empty() || impl_->stopping;
    });

    if (impl_->queue.empty()) {
        return Task{nullptr, nullptr};
    }

    Task task = std::move(impl_->queue.front());
    impl_->queue.pop();
    return task;
}

Reactor& ThreadPool::reactor(int index) {
    return *reactors_[index];
}

} // namespace cephyr
