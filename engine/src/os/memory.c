#include "memory.h"
#include "ds/cqueue.h"
#include "ds/dlist.h"
#include "ds/hashtable.h"

const char *memory_policy_name(mem_policy_t policy) {
    static const char *const names[] = {"FIRST","BEST","WORST","BUDDY","FIFO","LRU","OPTIMAL"};
    return names[policy];
}

typedef struct {
    mem_view_t view;
    mem_observer_t observer;
    void *context;
} memory_t;

static bool emit(memory_t *m, trace_event_t event, const char *description) {
    return m->observer == NULL || m->observer(&m->view, event, description, m->context);
}

static void record_block(mem_view_t *v, mem_block_t block) {
    v->blocks[v->blocks_count++] = block;
    if (block.pid < 0) {
        v->metrics.free_units += block.size;
        if (block.size > v->metrics.largest_free) v->metrics.largest_free = block.size;
    } else {
        v->metrics.internal += block.size - block.requested;
    }
}

static void reset_blocks(mem_view_t *v) {
    v->blocks_count = 0;
    v->metrics.free_units = 0;
    v->metrics.largest_free = 0;
    v->metrics.internal = 0;
}

typedef struct block_link {
    mem_block_t block;
    struct block_link *next;
} block_link_t;

static bool contiguous_step(memory_t *m, block_link_t *head, trace_event_t event, const char *message) {
    reset_blocks(&m->view);
    for (block_link_t *link = head; link != NULL; link = link->next) {
        record_block(&m->view, link->block);
    }
    return emit(m, event, message);
}

static bool contiguous(const mem_input_t *in, mem_policy_t policy, memory_t *m) {
    block_link_t pool[MEM_OPS + 1] = {{.block = {0, in->total, -1, 0, 0}}};
    int used = 1;
    m->view.metrics.free_units = in->total;
    m->view.metrics.largest_free = in->total;
    if (!contiguous_step(m, pool, TRACE_STATE_CHANGE, "Memory starts as one free block.")) return false;
    for (int i = 0; i < in->count; i++) {
        mem_op_t op = in->operations[i];
        m->view.operation = i;
        m->view.pid = op.pid;
        block_link_t *allocated = NULL, *chosen = NULL, *previous = NULL, *before = NULL;
        for (block_link_t *link = pool; link != NULL; previous = link, link = link->next) {
            const mem_block_t *block = &link->block;
            if (block->pid == op.pid) {
                allocated = link;
                before = previous;
            }
            if (block->pid < 0 && block->size >= op.size &&
                (chosen == NULL ||
                 (policy == MEM_BEST && block->size < chosen->block.size) ||
                 (policy == MEM_WORST && block->size > chosen->block.size))) {
                chosen = link;
            }
        }
        if (op.release) {
            if (allocated == NULL) {
                if (!emit(m, TRACE_REQUEST_DENIED, "There is no allocation for this PID.")) return false;
                continue;
            }
            allocated->block.pid = -1;
            allocated->block.requested = 0;
            if (!contiguous_step(m, pool, TRACE_FREE, "Released the process block.")) return false;
            if (before != NULL && before->block.pid < 0) {
                before->block.size += allocated->block.size;
                before->next = allocated->next;
                allocated = before;
                if (!contiguous_step(m, pool, TRACE_MERGE, "Coalesced with the preceding free block.")) return false;
            }
            if (allocated->next != NULL && allocated->next->block.pid < 0) {
                allocated->block.size += allocated->next->block.size;
                allocated->next = allocated->next->next;
                if (!contiguous_step(m, pool, TRACE_MERGE, "Coalesced with the following free block.")) return false;
            }
        } else if (allocated != NULL || chosen == NULL) {
            m->view.metrics.failures++;
            if (!emit(m, TRACE_ALLOC_FAIL, allocated != NULL ?
                      "The PID already has an allocation." : "No free span can fit the request.")) return false;
        } else {
            mem_block_t *block = &chosen->block;
            if (block->size > op.size) {
                block_link_t *remainder = &pool[used++];
                *remainder = (block_link_t){{block->address + op.size, block->size - op.size, -1, 0, 0}, chosen->next};
                block->size = op.size;
                chosen->next = remainder;
                if (!contiguous_step(m, pool, TRACE_SPLIT, "Split the selected free span.")) return false;
            }
            block->pid = op.pid;
            block->requested = op.size;
            if (!contiguous_step(m, pool, TRACE_ALLOC, "Allocated the selected span.")) return false;
        }
    }
    return true;
}

enum { BUDDY_NODES = 8192, BUDDY_UNUSED = 0, BUDDY_SPLIT = 1, BUDDY_FREE = 2, BUDDY_USED = 3 };
typedef struct { int state, pid, requested, next; } buddy_node_t;
typedef struct {
    buddy_node_t nodes[BUDDY_NODES];
    int lists[MEM_ORDERS];
    int max_order;
} buddy_t;

static int block_order(int size) {
    int order = 0;
    for (; size > 1; size /= 2) order++;
    return order;
}

static void buddy_add(buddy_t *b, int node, int order) {
    b->nodes[node] = (buddy_node_t){BUDDY_FREE, -1, 0, b->lists[order]};
    b->lists[order] = node;
}

static void buddy_remove(buddy_t *b, int node, int order) {
    int *slot = &b->lists[order];
    while (*slot != node) slot = &b->nodes[*slot].next;
    *slot = b->nodes[node].next;
    b->nodes[node].next = 0;
}

static void buddy_walk(const buddy_t *b, mem_view_t *view, int node, int start, int size) {
    const buddy_node_t *entry = &b->nodes[node];
    if (entry->state == BUDDY_SPLIT) {
        buddy_walk(b, view, node * 2, start, size / 2);
        buddy_walk(b, view, node * 2 + 1, start + size / 2, size / 2);
    } else {
        record_block(view, (mem_block_t){start, size, entry->pid, entry->requested, node});
    }
}

static bool buddy_step(memory_t *m, const buddy_t *b, trace_event_t event, const char *message) {
    reset_blocks(&m->view);
    buddy_walk(b, &m->view, 1, 0, m->view.metrics.total);
    int entry = 0;
    m->view.free_order_count = b->max_order + 1;
    for (int order = 0; order <= b->max_order; order++) {
        m->view.free_counts[order] = 0;
        int first_at_depth = 1 << (b->max_order - order);
        for (int node = b->lists[order]; node != 0; node = b->nodes[node].next) {
            m->view.free_addresses[entry++] = (node - first_at_depth) << order;
            m->view.free_counts[order]++;
        }
    }
    return emit(m, event, message);
}

static bool buddy_allocate(memory_t *m, buddy_t *b, mem_op_t op, int minimum) {
    int order = block_order(minimum);
    while (order <= b->max_order && (1 << order) < op.size) order++;
    int found = order;
    while (found <= b->max_order && b->lists[found] == 0) found++;
    if (found > b->max_order) {
        m->view.metrics.failures++;
        return emit(m, TRACE_ALLOC_FAIL, "No buddy block can fit the request.");
    }
    int node = b->lists[found];
    while (found > order) {
        buddy_remove(b, node, found--);
        b->nodes[node].state = BUDDY_SPLIT;
        node *= 2;
        buddy_add(b, node + 1, found);
        buddy_add(b, node, found);
        if (!buddy_step(m, b, TRACE_SPLIT, "Split a buddy block into equal halves.")) return false;
    }
    buddy_remove(b, node, order);
    b->nodes[node] = (buddy_node_t){BUDDY_USED, op.pid, op.size, 0};
    return buddy_step(m, b, TRACE_ALLOC, "Allocated the smallest available buddy order that fits.");
}

static bool buddy_release(memory_t *m, buddy_t *b, mem_block_t block) {
    int node = block.node, address = block.address;
    int order = block_order(block.size);
    buddy_add(b, node, order);
    if (!buddy_step(m, b, TRACE_FREE, "Released the buddy block.")) return false;
    while (node > 1) {
        int buddy_address = address ^ (1 << order);
        int buddy_node = (1 << (b->max_order - order)) + (buddy_address >> order);
        if (b->nodes[buddy_node].state != BUDDY_FREE) break;
        buddy_remove(b, node, order);
        buddy_remove(b, buddy_node, order);
        b->nodes[node].state = BUDDY_UNUSED;
        b->nodes[buddy_node].state = BUDDY_UNUSED;
        if (buddy_address < address) address = buddy_address;
        node /= 2;
        buddy_add(b, node, ++order);
        if (!buddy_step(m, b, TRACE_MERGE, "Merged two free buddies into their parent.")) return false;
    }
    return true;
}

static bool buddy(const mem_input_t *in, memory_t *m) {
    buddy_t b = {.max_order = block_order(in->total)};
    buddy_add(&b, 1, b.max_order);
    if (!buddy_step(m, &b, TRACE_STATE_CHANGE, "Buddy memory starts at the root order.")) return false;
    for (int i = 0; i < in->count; i++) {
        mem_op_t op = in->operations[i];
        m->view.operation = i;
        m->view.pid = op.pid;
        int index = 0;
        while (index < m->view.blocks_count && m->view.blocks[index].pid != op.pid) index++;
        bool exists = index < m->view.blocks_count;
        if (op.release && exists) {
            if (!buddy_release(m, &b, m->view.blocks[index])) return false;
        } else if (op.release) {
            if (!emit(m, TRACE_REQUEST_DENIED, "There is no allocation for this PID.")) return false;
        } else if (exists) {
            m->view.metrics.failures++;
            if (!emit(m, TRACE_ALLOC_FAIL, "The PID already has an allocation.")) return false;
        } else if (!buddy_allocate(m, &b, op, in->minimum)) {
            return false;
        }
    }
    return true;
}

static int optimal_victim(const mem_input_t *in, const int *frames, int reference) {
    int victim = 0, latest = -1;
    for (int slot = 0; slot < in->frames; slot++) {
        int future = reference + 1;
        while (future < in->count && in->pages[future] != frames[slot]) future++;
        if (future > latest) {
            latest = future;
            victim = slot;
        }
    }
    return victim;
}

static bool paging(const mem_input_t *in, mem_policy_t policy, memory_t *m) {
    mem_view_t *v = &m->view;
    cqueue_t fifo = {0};
    hashtable_t lookup = {0};
    dlist_t recency;
    dlist_init(&recency);
    dlist_node_t *nodes[MEM_FRAMES] = {0};
    bool ok = (policy != MEM_FIFO || cqueue_init(&fifo, (size_t)in->frames)) &&
              (policy != MEM_LRU || hashtable_init(&lookup, (size_t)in->frames * 2));
    v->frame_count = in->frames;
    for (int slot = 0; slot < in->frames; slot++) v->frames[slot] = -1;
    if (ok) ok = emit(m, TRACE_STATE_CHANGE, "All frames start empty.");
    int filled = 0;
    for (int i = 0; ok && i < in->count; i++) {
        int page = in->pages[i], slot = -1;
        if (policy == MEM_LRU) {
            (void)hashtable_get(&lookup, page, &slot);
        } else {
            for (int j = 0; j < filled; j++) if (v->frames[j] == page) slot = j;
        }
        bool hit = slot >= 0;
        v->victim = -1;
        if (hit) {
            v->metrics.hits++;
            if (policy == MEM_LRU) (void)dlist_move_front(&recency, nodes[slot]);
        } else {
            v->metrics.faults++;
            if (filled < in->frames) {
                slot = filled++;
            } else if (policy == MEM_FIFO) {
                (void)cqueue_dequeue(&fifo, &slot);
            } else if (policy == MEM_LRU) {
                slot = recency.tail->value;
                (void)hashtable_remove(&lookup, v->frames[slot], NULL);
            } else {
                slot = optimal_victim(in, v->frames, i);
            }
            v->victim = v->frames[slot];
            v->frames[slot] = page;
            if (policy == MEM_FIFO) ok = cqueue_enqueue(&fifo, slot);
            if (policy == MEM_LRU) {
                if (nodes[slot] == NULL) nodes[slot] = dlist_push_front(&recency, slot);
                else (void)dlist_move_front(&recency, nodes[slot]);
                ok = nodes[slot] != NULL && hashtable_put(&lookup, page, slot);
            }
        }
        v->operation = i;
        v->page = page;
        v->slot = slot;
        v->order_count = 0;
        if (policy == MEM_LRU) {
            for (dlist_node_t *n = recency.head; n != NULL; n = n->next) {
                v->order[v->order_count++] = v->frames[n->value];
            }
        } else if (policy == MEM_FIFO) {
            for (size_t j = 0; j < fifo.size; j++) {
                v->order[v->order_count++] = v->frames[fifo.items[(fifo.head + j) % fifo.capacity]];
            }
        }
        if (ok) ok = emit(m, hit ? TRACE_PAGE_HIT : TRACE_PAGE_FAULT, hit ? "Page already resides in a frame." :
                          v->victim < 0 ? "Loaded the page into an empty frame." : "Evicted a page and loaded the reference.");
    }
    cqueue_destroy(&fifo);
    hashtable_destroy(&lookup);
    dlist_destroy(&recency);
    return ok;
}

bool memory_run(const mem_input_t *in, mem_policy_t policy, mem_observer_t observer, void *context,
                mem_metrics_t *result) {
    memory_t m = {.view = {.pid = -1, .page = -1, .victim = -1, .slot = -1, .operation = -1,
                          .metrics = {.total = in->total}}, .observer = observer, .context = context};
    bool ok = policy <= MEM_WORST ? contiguous(in, policy, &m) :
              policy == MEM_BUDDY ? buddy(in, &m) : paging(in, policy, &m);
    *result = m.view.metrics;
    return ok;
}
