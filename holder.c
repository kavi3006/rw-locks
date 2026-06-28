/* holder.c */

#include <holder.h>
#include <scheduling.h>
#include <stdlib.h>

int count_holders(holder_t *handle) {
    /*
     * TODO: Walk the linked list starting at handle and return the number
     * of nodes. Return 0 for an empty list.
     */
    return 0;
}

bool exists_holder(holder_t *handle, holder_t holder) {
    /*
     * TODO: Return true if a node whose thread field equals holder.thread
     * exists in the list. Match on thread identity only (not priority).
     */
    return false;
}

void insert_holder(holder_t **handle, holder_t holder) {
    /*
     * TODO: Allocate a new holder_t node, copy holder.thread and holder.prio
     * into it, and prepend it to the list pointed to by *handle.
     */
}

void remove_holder(holder_t **handle, holder_t holder) {
    /*
     * TODO: Find the node whose thread field equals holder.thread, remove it
     * from the list, and free it. Do nothing if no such node exists.
     */
}

tprio_t get_max_prio(holder_t *handle) {
    /*
     * TODO: Walk the list, call get_prio() on each node's thread, and return
     * the highest value found. Return -9999 for an empty list.
     */
    return (tprio_t)0;
}

tprio_t get_min_prio(holder_t *handle) {
    /*
     * TODO: Walk the list, call get_prio() on each node's thread, and return
     * the lowest value found. Return 9999 for an empty list.
     */
    return (tprio_t)0;
}

void set_holders_prio(holder_t *handle, tprio_t prio) {
    /*
     * TODO: Walk the list and call set_prio(node->thread, prio) for each node.
     */
}

tprio_t get_holders_prio(holder_t *handle, holder_t holder) {
    /*
     * TODO: Find the node whose thread field equals holder.thread and return
     * its stored prio field. Return 0 if no matching node is found.
     *
     * Note: this returns the *stored* priority (the value recorded when the
     * thread was inserted), not the current live scheduling priority.
     */
    return (tprio_t)0;
}
