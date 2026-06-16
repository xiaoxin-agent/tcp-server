# 0002-reactor-owned-buffer.md

Buffers (read and write) live on the Connection object owned by its Reactor thread. Worker threads access them through a per-connection atomic state machine — only one thread ever touches a buffer at a time.

This avoids data copying that would occur with message-passing (Worker-owned buffer approach), at the cost of requiring a careful state machine to prevent races between Reactor and Worker on the same Connection.
