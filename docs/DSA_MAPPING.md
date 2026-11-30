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

Contiguous allocation uses a forward-linked block list with address and ownership
metadata. Buddy memory stores a binary tree as indexed parent and child positions,
with intrusive singly linked free lists for each size order. Page replacement uses
an array for frame slots, a circular queue for FIFO order, and a chained hash table
plus a doubly linked list for LRU recency. Deadlock detection uses an adjacency list
and explicit DFS stack alongside the matrix finish queue.
