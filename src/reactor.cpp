#include "cephyr/reactor.h"
#include "cephyr/thread_pool.h"

#include <unistd.h>
#include <cstring>
#include <cerrno>
#include <iostream>
#include <sys/eventfd.h>

namespace cephyr {
namespace {

constexpr size_t READ_BUF_SIZE = 65536;

int make_eventfd() {
    int fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (fd < 0) {
        std::cerr << "eventfd: " << strerror(errno) << std::endl;
    }
    return fd;
}

int make_epoll() {
    int fd = epoll_create1(EPOLL_CLOEXEC);
    if (fd < 0) {
        std::cerr << "epoll_create1: " << strerror(errno) << std::endl;
    }
    return fd;
}

void add_fd_to_epoll(int epfd, int fd, uint32_t events, void* ptr) {
    epoll_event ev;
    ev.events = events;
    ev.data.ptr = ptr;
    if (epoll_ctl(epfd, EPOLL_CTL_ADD, fd, &ev) < 0) {
        std::cerr << "epoll_ctl ADD: " << strerror(errno) << std::endl;
    }
}

} // anonymous namespace

Reactor::Reactor(ThreadPool& pool)
    : pool_(pool)
{
    epoll_fd_ = make_epoll();
    wake_fd_ = make_eventfd();
    add_fd_to_epoll(epoll_fd_, wake_fd_, EPOLLIN, nullptr);
}

Reactor::~Reactor() {
    stop();
    if (epoll_fd_ >= 0) ::close(epoll_fd_);
    if (wake_fd_ >= 0) ::close(wake_fd_);
}

void Reactor::add_connection(std::shared_ptr<Connection> conn, uint32_t events) {
    auto ptr = conn.get();
    connections_.insert(std::move(conn));
    add_fd_to_epoll(epoll_fd_, ptr->fd(), events | EPOLLONESHOT, static_cast<void*>(ptr));
}

void Reactor::mod_connection(Connection& conn, uint32_t events) {
    epoll_event ev;
    ev.events = events | EPOLLONESHOT;
    ev.data.ptr = &conn;
    epoll_ctl(epoll_fd_, EPOLL_CTL_MOD, conn.fd(), &ev);
}

void Reactor::del_connection(Connection& conn) {
    epoll_ctl(epoll_fd_, EPOLL_CTL_DEL, conn.fd(), nullptr);
}

void Reactor::stop() {
    running_ = false;
    // wake up the epoll wait by writing to eventfd
    uint64_t val = 1;
    write(wake_fd_, &val, sizeof(val));
}

void Reactor::run(std::function<void()> on_event) {
    running_ = true;
    constexpr int MAX_EVENTS = 1024;
    epoll_event events[MAX_EVENTS];

    while (running_) {
        int n = epoll_wait(epoll_fd_, events, MAX_EVENTS, -1);
        if (n < 0) {
            if (errno == EINTR) continue;
            std::cerr << "epoll_wait: " << strerror(errno) << std::endl;
            break;
        }

        for (int i = 0; i < n; ++i) {
            if (events[i].data.ptr == nullptr) {
                // wake_fd notification
                handle_wake();
                continue;
            }

            auto* conn = static_cast<Connection*>(events[i].data.ptr);
            uint32_t ev = events[i].events;

            if (ev & (EPOLLERR | EPOLLHUP)) {
                handle_error(conn->shared_from_this());
            } else if (ev & EPOLLIN) {
                handle_read(conn->shared_from_this());
            } else if (ev & EPOLLOUT) {
                handle_write(conn->shared_from_this());
            }
        }

        if (on_event) on_event();
    }
}

void Reactor::handle_wake() {
    uint64_t val;
    read(wake_fd_, &val, sizeof(val));
}

void Reactor::handle_read(std::shared_ptr<Connection> conn) {
    // Read into buffer
    auto& buf = conn->read_buffer();
    buf.resize(READ_BUF_SIZE);

    ssize_t n = read(conn->fd(), buf.data(), buf.size());
    if (n <= 0) {
        conn->close();
        del_connection(*conn);
        connections_.erase(conn);
        return;
    }

    buf.resize(static_cast<size_t>(n));

    // Transition to Processing and hand off to worker
    if (conn->try_transition(ConnState::Idle, ConnState::Processing) ||
        conn->try_transition(ConnState::Idle, ConnState::Reading) ||
        conn->try_transition(ConnState::Reading, ConnState::Processing)) {
        // Force state to Processing (we own it now after successful transition)
        conn->force_state(ConnState::Processing);
        pool_.post_task(Task{std::move(conn), this});
    }
    // If we can't transition (Worker already owns it), data is left in buffer.
    // Worker will see it upon receiving the task.
}

void Reactor::handle_write(std::shared_ptr<Connection> conn) {
    auto& buf = conn->write_buffer();
    if (buf.empty()) {
        // Nothing to write — re-arm for reads
        conn->force_state(ConnState::Idle);
        mod_connection(*conn, EPOLLIN);
        return;
    }

    ssize_t n = write(conn->fd(), buf.data(), buf.size());
    if (n <= 0) {
        conn->close();
        del_connection(*conn);
        connections_.erase(conn);
        return;
    }

    if (static_cast<size_t>(n) < buf.size()) {
        buf.erase(buf.begin(), buf.begin() + n);
        // Need to write more — re-arm EPOLLOUT
        mod_connection(*conn, EPOLLOUT);
    } else {
        buf.clear();
        conn->force_state(ConnState::Idle);
        mod_connection(*conn, EPOLLIN);
    }
}

void Reactor::handle_error(std::shared_ptr<Connection> conn) {
    conn->close();
    del_connection(*conn);
    connections_.erase(conn);
}

} // namespace cephyr
