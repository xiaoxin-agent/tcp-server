#include <iostream>
#include <vector>
#include <thread>
#include <atomic>
#include <chrono>
#include <cstring>
#include <string>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <netdb.h>
#include <poll.h>
#include <fcntl.h>

using Clock = std::chrono::steady_clock;

struct BenchResult {
    int64_t total_requests{0};
    int64_t total_bytes{0};
    double duration_sec{0};
    int errors{0};

    double req_per_sec() const { return duration_sec > 0 ? total_requests / duration_sec : 0; }
    double mb_per_sec() const { return duration_sec > 0 ? (total_bytes / 1e6) / duration_sec : 0; }
};

struct Config {
    std::string host = "127.0.0.1";
    uint16_t port = 8080;
    int num_connections = 100;
    int num_threads = 4;
    std::string payload = "Hello from Cephyr benchmark client!";
    int duration_sec = 10;
    bool pipeline = false;
};

int connect_server(const std::string& host, uint16_t port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;

    struct sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, host.c_str(), &addr.sin_addr);

    if (connect(fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        close(fd);
        return -1;
    }

    return fd;
}

void run_worker(const Config& cfg, BenchResult& result, int start_conn, int num_conns) {
    const auto& payload = cfg.payload;
    std::vector<char> buf(4096);

    // Pre-connect
    std::vector<int> fds;
    fds.reserve(num_conns);
    for (int i = 0; i < num_conns; ++i) {
        int fd = connect_server(cfg.host, cfg.port);
        if (fd < 0) {
            result.errors++;
        } else {
            fds.push_back(fd);
        }
    }

    if (fds.empty()) return;

    auto start = Clock::now();
    auto end = start + std::chrono::seconds(cfg.duration_sec);

    while (Clock::now() < end) {
        for (int fd : fds) {
            // Send
            ssize_t sent = write(fd, payload.data(), payload.size());
            if (sent <= 0) {
                result.errors++;
                close(fd);
                int new_fd = connect_server(cfg.host, cfg.port);
                if (new_fd >= 0) {
                    fd = new_fd; // Won't affect the vector, but keeps going
                }
                continue;
            }

            // Read echo
            ssize_t n = read(fd, buf.data(), buf.size());
            if (n <= 0) {
                result.errors++;
                close(fd);
                continue;
            }

            result.total_bytes += n;
            result.total_requests++;
        }

        // Reconnect any closed connections
        for (auto it = fds.begin(); it != fds.end(); ) {
            if (*it < 0) {
                int new_fd = connect_server(cfg.host, cfg.port);
                if (new_fd >= 0) {
                    *it = new_fd;
                }
                it++;
            } else {
                it++;
            }
        }
    }

    auto elapsed = std::chrono::duration_cast<std::chrono::duration<double>>(
        Clock::now() - start);
    result.duration_sec = elapsed.count();

    for (int fd : fds) {
        if (fd >= 0) close(fd);
    }
}

void print_result(const BenchResult& combined, const Config& cfg) {
    std::cout << "\n=== Cephyr Benchmark Results ===" << std::endl;
    std::cout << "Threads:    " << cfg.num_threads << std::endl;
    std::cout << "Conns/thread: " << cfg.num_connections / cfg.num_threads << std::endl;
    std::cout << "Duration:   " << cfg.duration_sec << "s" << std::endl;
    std::cout << "Payload:    " << cfg.payload.size() << " bytes" << std::endl;
    std::cout << "Requests:   " << combined.total_requests << std::endl;
    std::cout << "Errors:     " << combined.errors << std::endl;
    std::cout << "RPS:        " << static_cast<int64_t>(combined.req_per_sec()) << std::endl;
    std::cout << "Throughput: " << combined.mb_per_sec() << " MB/s" << std::endl;
    std::cout << "================================" << std::endl;
}

int main(int argc, char* argv[]) {
    Config cfg;

    // Parse args: [host] [port] [connections] [threads] [duration]
    if (argc > 1) cfg.host = argv[1];
    if (argc > 2) cfg.port = static_cast<uint16_t>(std::atoi(argv[2]));
    if (argc > 3) cfg.num_connections = std::atoi(argv[3]);
    if (argc > 4) cfg.num_threads = std::atoi(argv[4]);
    if (argc > 5) cfg.duration_sec = std::atoi(argv[5]);

    if (cfg.num_connections < cfg.num_threads) {
        cfg.num_connections = cfg.num_threads;
    }

    int conns_per_thread = cfg.num_connections / cfg.num_threads;
    int remainder = cfg.num_connections % cfg.num_threads;

    std::vector<std::thread> threads;
    std::vector<BenchResult> results(cfg.num_threads);

    std::cout << "Benchmark: " << cfg.host << ":" << cfg.port
              << ", " << cfg.num_connections << " connections, "
              << cfg.num_threads << " threads, "
              << cfg.duration_sec << "s" << std::endl;

    auto start = Clock::now();

    for (int i = 0; i < cfg.num_threads; ++i) {
        int nc = conns_per_thread + (i < remainder ? 1 : 0);
        threads.emplace_back(run_worker, std::cref(cfg), std::ref(results[i]),
                             i * conns_per_thread, nc);
    }

    for (auto& t : threads) {
        t.join();
    }

    auto elapsed = std::chrono::duration_cast<std::chrono::duration<double>>(
        Clock::now() - start);

    BenchResult combined;
    for (auto& r : results) {
        combined.total_requests += r.total_requests;
        combined.total_bytes += r.total_bytes;
        combined.errors += r.errors;
    }
    combined.duration_sec = elapsed.count();

    print_result(combined, cfg);

    return 0;
}
