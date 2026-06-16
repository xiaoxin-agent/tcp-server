#include "cephyr/worker.h"
#include "cephyr/thread_pool.h"
#include "cephyr/connection.h"
#include "cephyr/reactor.h"

#include <cstring>
#include <iostream>
#include <unistd.h>

namespace cephyr {

Worker::Worker(int id, ThreadPool& pool)
    : id_(id), pool_(pool) {}

Worker::~Worker() = default;

void Worker::operator()() {
    while (true) {
        Task task = pool_.pop_task();
        if (!task.conn) {
            // Sentinel: thread pool is shutting down
            break;
        }

        auto& conn = *task.conn;
        auto& read_buf = conn.read_buffer();
        auto& write_buf = conn.write_buffer();

        // Echo: copy read buffer into write buffer
        write_buf.assign(read_buf.begin(), read_buf.end());
        read_buf.clear();

        // Transition to ReadyToWrite
        conn.force_state(ConnState::ReadyToWrite);

        // Signal the reactor to arm EPOLLOUT
        if (conn.fd() >= 0) {
            task.reactor->mod_connection(conn, EPOLLOUT);
            // Wake the reactor if it's blocked in epoll_wait
            uint64_t val = 1;
            int wfd = task.reactor->wake_fd();
            write(wfd, &val, sizeof(val));
        }
    }
}

} // namespace cephyr
