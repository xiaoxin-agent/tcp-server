# 0001-multi-reactor-architecture.md

Multi-reactor (M epoll threads) + dedicated acceptor thread + per-connection atomic state machine for lock-free Worker communication.

This avoids the single-reactor bottleneck, keeps acceptable serialization cheap (eventfd per Reactor), and eliminates mutex contention for buffer access. The trade-off is more complex Connection lifecycle management — a Connection must be removed from its Reactor's epoll set before close.
