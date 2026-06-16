# Cephyr — High-Concurrency TCP Server

A high-concurrency TCP echo server in C++17, using **multi-reactor architecture** with epoll and a thread pool on Linux.

> **Cephyr** = C++ + epoll. Designed for benchmarking and iterative optimization.

## Architecture

```
┌──────────────┐     accept()     ┌──────────────┐
│   Acceptor   │ ───────────────► │  Reactor[0]  │
│  (1 thread)  │  eventfd wake    │  (epoll fd)  │
│              │                  │              │
│ round-robin  │                  │  Connection  │──┐
│ dispatch     │                  │  set (N/M)   │  │
│              │                  └──────────────┘  │
│              │                  ┌──────────────┐  │
│              │ ───────────────► │  Reactor[1]  │  │
│              │  eventfd wake    │  (epoll fd)  │  │
│              │                  │              │  │
│              │                  │  Connection  │──┤
│              │                  │  set (N/M)   │  │
│              │                  └──────────────┘  │
└──────────────┘                                    │
                                                    │
                                        ┌───────────┤
                                        ▼           ▼
                                 ┌─────────────┐ ┌─────────────┐
                                 │  Worker[0]  │ │  Worker[1]  │
                                 │             │ │             │
                                 │   Task Q    │ │   Task Q    │
                                 └─────────────┘ └─────────────┘

```

### Key Design Decisions

| Decision | Choice | Rationale |
|----------|--------|-----------|
| Reactor model | Multi-reactor (M threads) | No single epoll bottleneck |
| Buffer ownership | Reactor-owned | Zero data copying to workers |
| Synchronization | Per-connection atomic state machine | No mutex contention |
| Accept distribution | Dedicated acceptor + round-robin via eventfd | Clean connection lifecycle |
| Epoll mode | EPOLLONESHOT | Thread-safe event dispatch |

[See all ADRs →](./docs/adr/)

## Quick Start

### Prerequisites

- Linux with epoll support
- CMake ≥ 3.14
- GCC ≥ 9 or Clang ≥ 10 (C++17)

### Build

```bash
# Clone and enter the project (or cd to it)
cd tcp-server/

# Configure and build
cmake -B build
cmake --build build

# The server binary is at:
#   build/cephyr_server
# The benchmark client is at:
#   build/bench/cephyr_bench
```

### Run

```bash
# Start the server (default: 0.0.0.0:8080, 2 reactors, 4 workers)
./build/cephyr_server

# Or customize:
#   ./build/cephyr_server <port> <reactors> <workers>
./build/cephyr_server 8080 4 8
```

### Test with netcat

```bash
echo "Hello Cephyr!" | nc -q1 127.0.0.1 8080
# Output: Hello Cephyr!
```

## Benchmarks

### Run

```bash
./build/bench/cephyr_bench <host> <port> <connections> <threads> <duration_sec>

# Example: 200 connections, 4 threads, 5 seconds
./build/bench/cephyr_bench 127.0.0.1 8080 200 4 5
```

### Baseline Results (ARM64, 2 reactors × 4 workers, 35-byte echo)

| Connections | RPS | Throughput | Errors |
|-------------|-----|------------|--------|
| 200 | ~30,000 | 1.0 MB/s | 0 |
| 500 | ~28,000 | 0.98 MB/s | 0 |
| 2000 | ~26,000 | 0.92 MB/s | 0 |

> Small payload (35 bytes) — throughput limited by syscall overhead per request.
> Larger payloads will shift the bottleneck from RPS to wire throughput.

## Optimisation Roadmap

- [ ] **Write coalescing** — batch multiple echo responses into a single `writev` call
- [ ] **SO_REUSEPORT** — kernel-level accept load balancing (eliminate eventfd wake)
- [ ] **Lock-free task queue** — replace mutex+CV worker queue with a ring buffer
- [ ] **Large-payload benchmarks** — 1K / 4K / 16K to find throughput ceiling
- [ ] **Reactor/worker ratio tuning** — empirical testing for optimal balance

## Project Structure

```
tcp-server/
├── CMakeLists.txt          # Build configuration
├── CONTEXT.md              # Domain glossary
├── docs/adr/               # Architecture Decision Records
├── include/cephyr/         # Public headers
│   ├── server.h            # Top-level server
│   ├── reactor.h           # Epoll reactor thread
│   ├── connection.h        # TCP connection + atomic state machine
│   ├── worker.h            # Worker thread
│   ├── thread_pool.h       # Thread pool + task queue
│   └── acceptor.h          # Accept thread
├── src/                    # Implementation
├── bench/                  # Benchmark client
└── tests/                  # Tests (coming soon)
```

## License

MIT
