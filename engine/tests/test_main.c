#include <stdio.h>

#include "ds/bintree.h"
#include "ds/cqueue.h"
#include "ds/dlist.h"
#include "ds/graph.h"
#include "ds/hashtable.h"
#include "ds/heap.h"
#include "ds/list.h"
#include "ds/queue.h"
#include "ds/stack.h"
#include "io/trace.h"
#include "test_harness.h"

int test_failures = 0;
int test_count = 0;

static void test_list(void) {
    list_t list;
    int value = 0;
    list_init(&list);
    TEST_ASSERT(list_push_back(&list, 2));
    TEST_ASSERT(list_push_front(&list, 1));
    TEST_ASSERT(list_push_back(&list, 3));
    TEST_ASSERT(list.size == 3U);
    TEST_ASSERT(list_find(&list, 2, &value) && value == 2);
    TEST_ASSERT(list_remove_first(&list, 1));
    TEST_ASSERT(list_remove_first(&list, 3));
    TEST_ASSERT(list.head == list.tail && list.head->value == 2);
    TEST_ASSERT(!list_remove_first(&list, 9));
    TEST_ASSERT(list.metrics.node_visits > 0U);
    list_destroy(&list);
    TEST_ASSERT(list.size == 0U && list.head == NULL && list.tail == NULL);
}

static void test_queue(void) {
    queue_t queue;
    int value = 0;
    queue_init(&queue);
    TEST_ASSERT(!queue_dequeue(&queue, &value));
    TEST_ASSERT(queue_enqueue(&queue, 10));
    TEST_ASSERT(queue_enqueue(&queue, 20));
    TEST_ASSERT(queue_peek(&queue, &value) && value == 10);
    TEST_ASSERT(queue_dequeue(&queue, &value) && value == 10);
    TEST_ASSERT(queue_dequeue(&queue, &value) && value == 20);
    TEST_ASSERT(queue.size == 0U && queue.front == NULL && queue.back == NULL);
    queue_destroy(&queue);
}

static void test_cqueue(void) {
    cqueue_t queue;
    int value = 0;
    TEST_ASSERT(!cqueue_init(&queue, 0U));
    TEST_ASSERT(cqueue_init(&queue, 3U));
    TEST_ASSERT(cqueue_enqueue(&queue, 1));
    TEST_ASSERT(cqueue_enqueue(&queue, 2));
    TEST_ASSERT(cqueue_enqueue(&queue, 3));
    TEST_ASSERT(!cqueue_enqueue(&queue, 4));
    TEST_ASSERT(cqueue_dequeue(&queue, &value) && value == 1);
    TEST_ASSERT(cqueue_enqueue(&queue, 4));
    TEST_ASSERT(cqueue_dequeue(&queue, &value) && value == 2);
    TEST_ASSERT(cqueue_dequeue(&queue, &value) && value == 3);
    TEST_ASSERT(cqueue_dequeue(&queue, &value) && value == 4);
    cqueue_destroy(&queue);
}

static void test_stack(void) {
    stack_t stack;
    int value = 0;
    TEST_ASSERT(stack_init(&stack, 1U));
    TEST_ASSERT(stack_push(&stack, 7));
    TEST_ASSERT(stack_push(&stack, 8));
    TEST_ASSERT(stack.capacity >= 2U);
    TEST_ASSERT(stack_peek(&stack, &value) && value == 8);
    TEST_ASSERT(stack_pop(&stack, &value) && value == 8);
    TEST_ASSERT(stack_pop(&stack, &value) && value == 7);
    TEST_ASSERT(!stack_pop(&stack, &value));
    stack_destroy(&stack);
}

static void test_heap(void) {
    heap_t heap;
    heap_item_t item;
    const heap_item_t values[] = {
        {4, 2, 0}, {2, 1, 4}, {1, 1, 2}, {3, 1, 2}, {9, 9, 0}
    };
    const int order[] = {1, 3, 2, 4, 9};
    size_t index;
    TEST_ASSERT(heap_init(&heap, 1U));
    for (index = 0U; index < sizeof(values) / sizeof(values[0]); index++) {
        TEST_ASSERT(heap_push(&heap, values[index]));
        TEST_ASSERT(heap_is_valid(&heap));
    }
    for (index = 0U; index < sizeof(order) / sizeof(order[0]); index++) {
        TEST_ASSERT(heap_pop(&heap, &item));
        TEST_ASSERT(item.value == order[index]);
        TEST_ASSERT(heap_is_valid(&heap));
    }
    TEST_ASSERT(!heap_pop(&heap, &item));
    TEST_ASSERT(heap.metrics.comparisons > 0U && heap.metrics.swaps > 0U);
    heap_destroy(&heap);
}

static void test_hashtable(void) {
    hashtable_t table;
    int value = 0;
    int key;
    TEST_ASSERT(hashtable_init(&table, 2U));
    for (key = -10; key < 40; key++) {
        TEST_ASSERT(hashtable_put(&table, key, key * 3));
    }
    TEST_ASSERT(table.capacity > 4U && table.size == 50U);
    for (key = -10; key < 40; key++) {
        TEST_ASSERT(hashtable_get(&table, key, &value) && value == key * 3);
    }
    TEST_ASSERT(hashtable_put(&table, 5, 99));
    TEST_ASSERT(hashtable_get(&table, 5, &value) && value == 99);
    TEST_ASSERT(hashtable_remove(&table, 5, &value) && value == 99);
    TEST_ASSERT(!hashtable_get(&table, 5, &value));
    TEST_ASSERT(!hashtable_remove(&table, 500, &value));
    hashtable_destroy(&table);
}

static void test_dlist(void) {
    dlist_t list;
    dlist_node_t *one;
    dlist_node_t *two;
    int value = 0;
    dlist_init(&list);
    one = dlist_push_front(&list, 1);
    two = dlist_push_front(&list, 2);
    TEST_ASSERT(one != NULL && two != NULL);
    TEST_ASSERT(dlist_move_front(&list, one));
    TEST_ASSERT(list.head == one && list.tail == two);
    TEST_ASSERT(dlist_find(&list, 2) == two);
    TEST_ASSERT(dlist_pop_back(&list, &value) && value == 2);
    TEST_ASSERT(dlist_remove(&list, one, &value) && value == 1);
    TEST_ASSERT(list.size == 0U && list.head == NULL && list.tail == NULL);
    dlist_destroy(&list);
}

static void test_bintree(void) {
    bintree_t tree;
    TEST_ASSERT(bintree_init(&tree, 16));
    TEST_ASSERT(bintree_leaf_count(&tree) == 1U);
    TEST_ASSERT(bintree_split(&tree, tree.root, 8, 8));
    TEST_ASSERT(!bintree_split(&tree, tree.root, 4, 4));
    TEST_ASSERT(bintree_split(&tree, tree.root->left, 4, 4));
    TEST_ASSERT(tree.size == 5U && bintree_leaf_count(&tree) == 3U);
    TEST_ASSERT(bintree_merge_leaves(&tree, tree.root->left));
    TEST_ASSERT(bintree_merge_leaves(&tree, tree.root));
    TEST_ASSERT(tree.size == 1U);
    bintree_destroy(&tree);
}

static void test_graph(void) {
    graph_t graph;
    const graph_edge_t *edge;
    TEST_ASSERT(graph_init(&graph, 4U));
    TEST_ASSERT(graph_add_edge(&graph, 0U, 1U));
    TEST_ASSERT(graph_add_edge(&graph, 0U, 2U));
    TEST_ASSERT(graph_add_edge(&graph, 0U, 1U));
    TEST_ASSERT(graph.edge_count == 2U);
    TEST_ASSERT(graph_has_edge(&graph, 0U, 2U));
    edge = graph_neighbors(&graph, 0U);
    TEST_ASSERT(edge != NULL);
    TEST_ASSERT(graph_remove_edge(&graph, 0U, 1U));
    TEST_ASSERT(!graph_has_edge(&graph, 0U, 1U));
    TEST_ASSERT(!graph_add_edge(&graph, 7U, 1U));
    graph_destroy(&graph);
}

int main(void) {
    TEST_ASSERT(trace_event_name(TRACE_DISPATCH) != NULL);
    TEST_ASSERT(trace_event_name(TRACE_DISPATCH)[0] == 'D');
    test_list();
    test_queue();
    test_cqueue();
    test_stack();
    test_heap();
    test_hashtable();
    test_dlist();
    test_bintree();
    test_graph();
    (void)printf("%d assertions, %d failures\n", test_count, test_failures);
    return test_failures == 0 ? 0 : 1;
}
