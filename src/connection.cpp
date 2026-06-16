#include "cephyr/connection.h"

#include <unistd.h>

namespace cephyr {

Connection::Connection(int fd) : fd_(fd) {}

Connection::~Connection() {
    if (fd_ >= 0) {
        ::close(fd_);
    }
}

bool Connection::try_transition(ConnState from, ConnState to) noexcept {
    auto expected = from;
    return state_.compare_exchange_strong(expected, to,
                                          std::memory_order_acq_rel);
}

void Connection::force_state(ConnState s) noexcept {
    state_.store(s, std::memory_order_release);
}

void Connection::close() {
    force_state(ConnState::Closing);
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
}

} // namespace cephyr
