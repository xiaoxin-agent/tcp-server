#include "cephyr/acceptor.h"
#include "cephyr/thread_pool.h"
#include "cephyr/reactor.h"
#include "cephyr/connection.h"

#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/eventfd.h>
#include <unistd.h>
#include <cstring>
#include <cerrno>
#include <iostream>
#include <arpa/inet.h>

namespace cephyr {

Acceptor::Acceptor(ThreadPool& pool, const std::string& host, uint16_t port)
    : pool_(pool)
    , host_(host)
    , port_(port)
    , listen_fd_(-1)
{
    wake_fd_ = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
}

Acceptor::~Acceptor() {
    stop();
    if (listen_fd_ >= 0) ::close(listen_fd_);
    if (wake_fd_ >= 0) ::close(wake_fd_);
}

void Acceptor::listen(int backlog) {
    listen_fd_ = socket(AF_INET6, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (listen_fd_ < 0) {
        std::cerr << "socket: " << strerror(errno) << std::endl;
        return;
    }

    // Allow both IPv4 and IPv6
    int no = 0;
    setsockopt(listen_fd_, IPPROTO_IPV6, IPV6_V6ONLY, &no, sizeof(no));

    int optval = 1;
    setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof(optval));
    setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEPORT, &optval, sizeof(optval));

    struct sockaddr_in6 addr{};
    addr.sin6_family = AF_INET6;
    addr.sin6_port = htons(port_);
    if (host_ == "0.0.0.0" || host_ == "::" || host_ == "*") {
        addr.sin6_addr = in6addr_any;
    } else {
        inet_pton(AF_INET6, host_.c_str(), &addr.sin6_addr);
    }

    if (::bind(listen_fd_, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::cerr << "bind: " << strerror(errno) << std::endl;
        return;
    }

    if (::listen(listen_fd_, backlog) < 0) {
        std::cerr << "listen: " << strerror(errno) << std::endl;
        return;
    }

    std::cout << "Listening on [" << host_ << "]:" << port_ << std::endl;
}

void Acceptor::run() {
    while (true) {
        struct sockaddr_in6 peer_addr{};
        socklen_t addrlen = sizeof(peer_addr);
        int fd = accept4(listen_fd_,
                         reinterpret_cast<struct sockaddr*>(&peer_addr),
                         &addrlen,
                         SOCK_NONBLOCK | SOCK_CLOEXEC);

        if (fd < 0) {
            if (errno == EINTR) continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                // No more connections — wait for a wake or poll
                // For simplicity, we keep looping. In production you'd epoll the listen_fd.
                continue;
            }
            std::cerr << "accept4: " << strerror(errno) << std::endl;
            break;
        }

        // Distribute round-robin to reactors
        int idx = next_reactor_.fetch_add(1) % pool_.num_reactors();
        auto& reactor = pool_.reactor(idx);

        auto conn = std::make_shared<Connection>(fd);
        reactor.add_connection(conn, EPOLLIN);

        // Wake the reactor so it processes the new connection
        uint64_t val = 1;
        write(reactor.wake_fd(), &val, sizeof(val));
    }
}

void Acceptor::stop() {
    uint64_t val = 1;
    if (wake_fd_ >= 0) write(wake_fd_, &val, sizeof(val));
}

} // namespace cephyr
