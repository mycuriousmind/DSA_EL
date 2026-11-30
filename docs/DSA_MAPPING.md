# Data Structure Mapping

| Concept | Implementation | OSim use |
|---|---|---|
| Array | owned C array | process input, frames, resource matrices |
| Singly linked list | `ds/list` | PCB registry, contiguous blocks |
| Doubly linked list | `ds/dlist` | LRU recency ordering |
| Linked queue | `ds/queue` | FCFS ready and I/O waiting |
| Circular array queue | `ds/cqueue` | Round Robin |
| Binary min-heap | `ds/heap` | SJF, SRTF, Priority |
| Queue collection | scheduler-owned array | MLQ and MLFQ |
| Array stack | `ds/stack` | iterative DFS |
| Binary tree | `ds/bintree` | buddy split hierarchy |
| Adjacency-list graph | `ds/graph` | resource allocation graph |
| Chained hash table | `ds/hashtable` | O(1)-average LRU page lookup |

Every module exposes per-instance operation counters. Showdown resets and reads these
counters around identical workloads.
