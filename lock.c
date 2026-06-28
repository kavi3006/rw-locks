/* lock.c */

#include <holder.h>
#include <lock.h>
#include <pthread.h>
#include <scheduling.h>
#include <stdio.h>

bool lock_create(lock_t *lock) {
    /*
     * TODO: Initialize all fields of the lock.
     *
     * Requirements:
     *   - Return false if lock is NULL.
     *   - Initialize lock->mutex and lock->cond.
     *   - Set lock->readers and lock->writers to NULL (empty lists).
     *   - Set lock->lprio to a sentinel "no priority" value (e.g. -9999).
     *   - Set lock->lstate to FREE.
     *   - Return true on success.
     */
    return false;
}

bool lock(lock_t *lock, lstate_t type) {
    /*
     * TODO: Acquire the lock in READ or WRITE mode (blocking).
     *
     * Requirements:
     *   - Return false if type is invalid (use isbadtype()).
     *   - A thread must not be able to acquire the same lock twice; return
     *     false if the calling thread already appears in readers or writers.
     *   - Hold lock->mutex while inspecting and modifying lock state.
     *   - READ mode: block while any writer holds the lock.
     *     Once granted, add the thread to lock->readers and set lstate = READ.
     *   - WRITE mode: block while any reader OR writer holds the lock.
     *     Once granted, add the thread to lock->writers and set lstate = WRITE.
     *   - Priority inheritance: while blocking, if the waiting thread's
     *     current priority exceeds lock->lprio, update lock->lprio and boost
     *     all current holders (readers and writers) to that priority.
     *   - After acquiring, if lock->lprio exceeds the thread's own priority,
     *     raise the thread's priority to lock->lprio.
     *   - Return true on success.
     *
     * Hint: use pthread_cond_wait(&lock->cond, &lock->mutex) to block.
     */
    return false;
}

bool try_lock(lock_t *descriptor, lstate_t type) {
    /*
     * TODO: Non-blocking attempt to acquire the lock.
     *
     * Requirements:
     *   - READ:  succeed (call lock()) only if lstate is FREE or READ.
     *   - WRITE: succeed (call lock()) only if lstate is FREE.
     *   - Return false immediately (without blocking) if the lock cannot be
     *     granted right now.
     */
    return false;
}

bool unlock(lock_t *lock) {
    /*
     * TODO: Release the lock held by the calling thread.
     *
     * Requirements:
     *   - Return false if the calling thread is not in readers or writers.
     *   - Hold lock->mutex for the entire operation.
     *   - Remove the calling thread from whichever list it appears in.
     *   - When the last reader (or the sole writer) is removed, set
     *     lstate = FREE and signal a waiting thread with pthread_cond_signal().
     *   - If the thread's priority was boosted (stored prio != lock->lprio),
     *     restore it to its original (stored) priority via set_prio().
     *   - Recompute lock->lprio as the max priority across all remaining
     *     holders (use get_max_prio() on both lists and max_prio() macro).
     *   - Propagate the updated lock->lprio to all remaining holders with
     *     set_holders_prio().
     *   - Return true on success.
     */
    return false;
}

bool lock_destroy(lock_t *lock) {
    /*
     * TODO: Destroy the lock and release all resources.
     *
     * Requirements:
     *   - Hold lock->mutex while cleaning up holder lists.
     *   - For every remaining reader and writer, restore the thread's stored
     *     priority with set_prio(), then remove it from the list.
     *   - Reset lock->readers, lock->writers, lock->lprio, and lock->lstate.
     *   - Wake all threads blocked on lock->cond with pthread_cond_broadcast().
     *   - Destroy lock->cond and lock->mutex (in that order, after unlocking).
     *   - Return true on success.
     */
    return false;
}
