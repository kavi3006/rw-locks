/* holder.c */

#include <holder.h>
#include <scheduling.h>
#include <stdlib.h>

int count_holders(holder_t *handle) {
    /*
     * TODO: Walk the linked list starting at handle and return the number
     * of nodes. Return 0 for an empty list.
     */
    int count = 0;
    for (; handle != NULL; handle = handle->next) {
        count++;
    }
    return count;
}

bool exists_holder(holder_t *handle, holder_t holder) {
    /*
     * TODO: Return true if a node whose thread field equals holder.thread
     * exists in the list. Match on thread identity only (not priority).
     */
    for (; handle != NULL; handle = handle->next) {
        if (pthread_equal(handle->thread, holder.thread)) {
            return true;
        }
    }
    return false;
}
void insert_holder(holder_t **handle, holder_t holder) {
    /*
     * TODO: Allocate a new holder_t node, copy holder.thread and holder.prio
     * into it, and prepend it to the list pointed to by *handle.
     */
    holder_t *node = malloc(sizeof(*node));
    if (node == NULL) {
        return;
    }
    node->thread = holder.thread;
    node->prio = holder.prio;
    node->next = *handle;
    *handle = node;
}

void remove_holder(holder_t **handle, holder_t holder) {
    /*
     * TODO: Find the node whose thread field equals holder.thread, remove it
     * from the list, and free it. Do nothing if no such node exists.
     */
    while (*handle != NULL) {
        if (pthread_equal((*handle)->thread, holder.thread)) {
            holder_t *node = *handle;
            *handle = node->next;
            free(node);
            return;
        }
        handle = &(*handle)->next;
    }
}

tprio_t get_max_prio(holder_t *handle) {
    /*
     * TODO: Walk the list, call get_prio() on each node's thread, and return
     * the highest value found. Return -9999 for an empty list.
     */
    tprio_t max = -9999;
    for (; handle != NULL; handle = handle->next) {
        max = max_prio(max, get_prio(handle->thread));
    }
    return max;
}

tprio_t get_min_prio(holder_t *handle) {
    /*
     * TODO: Walk the list, call get_prio() on each node's thread, and return
     * the lowest value found. Return 9999 for an empty list.
     */
    tprio_t min = 9999;
    for (; handle != NULL; handle = handle->next) {
        min = min_prio(min, get_prio(handle->thread));
    }
    return min;
}
void set_holders_prio(holder_t *handle, tprio_t prio) {
    /*
     * TODO: Walk the list and call set_prio(node->thread, prio) for each node.
     */
    for (; handle != NULL; handle = handle->next) {
        set_prio(handle->thread, prio);
    }
}

tprio_t get_holders_prio(holder_t *handle, holder_t holder) {
    /*
     * TODO: Find the node whose thread field equals holder.thread and return
     * its stored prio field. Return 0 if no matching node is found.
     *
     * Note: this returns the *stored* priority (the value recorded when the
     * thread was inserted), not the current live scheduling priority.
     */
    for (; handle != NULL; handle = handle->next) {
        if (pthread_equal(handle->thread, holder.thread)) {
            return handle->prio;
        }
    }
    return 0;
}
