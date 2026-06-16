# Cephyr

A high-concurrency TCP server in C++17, using multi-reactor + thread pool + epoll on Linux.
Designed for benchmarking and iterative optimization.

## Language

**Connection**:
A TCP client link identified by a file descriptor.
_Avoid_: Client, socket, link

**Session**:
Application-layer state bound to a Connection: read/write buffers, protocol parse state.
Destroyed when its Connection closes.
_Avoid_: Context, handler

**Reactor Thread**:
A thread that runs its own `epoll_wait` loop, owns a subset of Connections, and dispatches ready events.
_Avoid_: IO thread, dispatcher, event loop

**Worker Thread**:
A thread that processes request data (for echo: identity copy). Receives tasks from Reactors.
_Avoid_: Processor, handler

**Acceptor Thread**:
A dedicated thread that calls `accept()` on the listening socket and assigns new Connections to Reactor Threads via eventfd.
_Avoid_: Main thread, listener

**Task**:
A work unit posted from a Reactor Thread to a Worker Thread (e.g. "process this Connection's received data").
_Avoid_: Job, work item

## Relationships

- An **Acceptor Thread** creates **Connections** and distributes them to **Reactor Threads**
- Each **Reactor Thread** owns a disjoint subset of **Connections**
- A **Connection** has exactly one **Session**
- A **Reactor Thread** posts **Tasks** to **Worker Threads**
- A **Worker Thread** writes response data back into a **Connection**'s send buffer and signals the owning **Reactor Thread**

## Key Architectural Decisions

- **Reactor-owned buffer**: Read/write buffers live on the Connection owned by the Reactor. Workers access them via per-connection atomic state machine — no locks.
- **Per-connection atomic state machine**: Reactor and Workers coordinate buffer access via atomic state transitions, not mutexes.
- **Multi-reactor**: M Reactor threads, each with its own epoll fd and Connection set. No single epoll bottleneck.
- **Dedicated Acceptor**: Accept runs on its own thread; new Connections are dispatched to Reactors via eventfd, not SO_REUSEPORT.

## Example dialogue

> **Dev:** "When a **Reactor** gets EPOLLIN on a **Connection**, does it read the data and post a **Task** immediately?"
> **Expert:** "Yes. It reads all available data into the **Connection**'s read buffer, transitions the state atomically to `Processing`, and posts a **Task** to a **Worker**."
> **Dev:** "What if the **Worker** needs to write back? Does it touch the **Connection** directly?"
> **Expert:** "It writes into the **Connection**'s write buffer, transitions to `ReadyToWrite`, and signals the **Reactor** via eventfd. The **Reactor** then arms EPOLLOUT."
> **Dev:** "No locks anywhere?"
> **Expert:** "Correct. The state machine guarantees only one thread touches the buffer at any time."

## Flagged ambiguities

- (none yet)
