#ifndef CEPHYR_CONNECTION_H
#define CEPHYR_CONNECTION_H

#include <cstddef>
#include <cstdint>
#include <vector>
#include <memory>
#include <atomic>

namespace cephyr {

/// Per-connection buffer access state (atomic, no locks).
enum class ConnState : uint8_t {
    Idle,           ///< No pending IO
    Reading,        ///< Reactor is reading into the buffer
    Processing,     ///< Worker is processing (owned by Worker)
    ReadyToWrite,   ///< Worker has written response; Reactor should arm EPOLLOUT
    Writing,        ///< Reactor is draining the write buffer
    Closing,        ///< Connection is being torn down
};

class Connection : public std::enable_shared_from_this<Connection> {
public:
    explicit Connection(int fd);
    ~Connection();

    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
    Connection(Connection&&) = delete;
    Connection& operator=(Connection&&) = delete;

    int fd() const noexcept { return fd_; }

    // --- Buffer access (only call when state guarantees ownership) ---
    std::vector<char>& read_buffer() noexcept { return read_buf_; }
    std::vector<char>& write_buffer() noexcept { return write_buf_; }

    // --- Atomic state machine ---
    ConnState state() const noexcept { return state_.load(std::memory_order_acquire); }
    bool try_transition(ConnState from, ConnState to) noexcept;
    void force_state(ConnState s) noexcept;

    /// Close the fd and mark Closing.
    void close();

private:
    int fd_;
    std::atomic<ConnState> state_{ConnState::Idle};
    std::vector<char> read_buf_;
    std::vector<char> write_buf_;
};

} // namespace cephyr

#endif // CEPHYR_CONNECTION_H
