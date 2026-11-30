# Complexity Reference

## Reusable structures

| Structure / operation | Time | Extra space |
|---|---:|---:|
| Singly list push front/back | O(1) | O(1) per node |
| Singly list find/remove | O(n) | O(1) |
| Linked queue enqueue/dequeue | O(1) | O(1) per node |
| Circular queue enqueue/dequeue | O(1) | O(capacity) |
| Growable stack push/pop | amortized O(1) / O(1) | O(n) |
| Binary heap push/pop/peek | O(log n) / O(log n) / O(1) | O(n) |
| Chained hash put/get/remove | average O(1), worst O(n) | O(n + buckets) |
| Doubly list node move/remove | O(1) | O(1) per node |
| Doubly list value find | O(n) | O(1) |
| Binary tree split/leaf merge | O(1) | O(1) per node |
| Binary tree traversal | O(n) | O(height) call stack |
| Adjacency-list edge lookup | O(out-degree) | O(V + E) total |

The hash table uses separate chaining and doubles before insertion would exceed a
0.75 load factor. The heap compares key, tie key, then value for deterministic order.

## Operation counters

`comparisons` counts key/value decisions, `swaps` counts element exchanges,
`pointer_moves` counts structural link/index or owned-buffer moves, and `node_visits`
counts nodes inspected during a traversal. Showdown documentation will define the
exact workload boundaries used when reporting them.
