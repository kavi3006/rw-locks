/* lock.c */

#include <holder.h>
#include <lock.h>
#include <pthread.h>
#include <scheduling.h>
#include <stdio.h>

bool lock_create(lock_t *lock) {
    /*
     * Initialize all fields of the lock.
     *
     * Requirements:
     *   - Return false if lock is NULL.
     *   - Initialize lock->mutex and lock->cond.
     *   - Set lock->readers and lock->writers to NULL (empty lists).
     *   - Set lock->lprio to a sentinel "no priority" value (e.g. -9999).
     *   - Set lock->lstate to FREE.
     *   - Return true on success.
     */
    if (lock == NULL) {
        return false;
    }
    if (pthread_mutex_init(&lock->mutex, NULL) != 0) {
        return false;
    }
    if (pthread_cond_init(&lock->cond, NULL) != 0) {
        pthread_mutex_destroy(&lock->mutex);
        return false;
    }
    lock->readers = NULL;
    lock->writers = NULL;
    lock->lprio = -9999;
    lock->lstate = FREE;
    return true;
}

bool lock(lock_t *lock, lstate_t type) {
    /*
     * Acquire the lock in READ or WRITE mode (blocking).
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
    if (lock == NULL || isbadtype(type)) {
        return false;
    }

    pthread_t self = curr_thread();
    tprio_t prio = get_prio(self);
    holder_t holder = {.thread = self, .prio = prio, .next = NULL};

    pthread_mutex_lock(&lock->mutex);
    if (exists_holder(lock->readers, holder) ||
        exists_holder(lock->writers, holder)) {
        pthread_mutex_unlock(&lock->mutex);
        return false;
    }

    while ((type == READ && lock->lstate == WRITE) ||
           (type == WRITE && lock->lstate != FREE)) {
        if (prio > lock->lprio) {
            lock->lprio = prio;
            set_holders_prio(lock->readers, prio);
            set_holders_prio(lock->writers, prio);
        }
        pthread_cond_wait(&lock->cond, &lock->mutex);
    }

    if (type == READ) {
        insert_holder(&lock->readers, holder);
        lock->lstate = READ;
    } else {
        insert_holder(&lock->writers, holder);
        lock->lstate = WRITE;
    }
    if (lock->lprio > prio) {
        set_prio(self, lock->lprio);
    }
    pthread_mutex_unlock(&lock->mutex);
    return true;
}

bool try_lock(lock_t *descriptor, lstate_t type) {
    /*
     * Non-blocking attempt to acquire the lock.
     *
     * Requirements:
     *   - READ:  succeed (call lock()) only if lstate is FREE or READ.
     *   - WRITE: succeed (call lock()) only if lstate is FREE.
     *   - Return false immediately (without blocking) if the lock cannot be
     *     granted right now.
     */
    if (descriptor == NULL || isbadtype(type)) {
        return false;
    }

    pthread_mutex_lock(&descriptor->mutex);
    bool available = type == READ ?
        (descriptor->lstate == FREE || descriptor->lstate == READ) :
        descriptor->lstate == FREE;
    pthread_mutex_unlock(&descriptor->mutex);

    return available && lock(descriptor, type);
}

bool unlock(lock_t *lock) {
    /*
     * Release the lock held by the calling thread.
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
    if (lock == NULL) {
        return false;
    }

    holder_t holder = {.thread = curr_thread(), .prio = 0, .next = NULL};
    pthread_mutex_lock(&lock->mutex);

    holder_t **holders = NULL;
    if (exists_holder(lock->readers, holder)) {
        holders = &lock->readers;
    } else if (exists_holder(lock->writers, holder)) {
        holders = &lock->writers;
    } else {
        pthread_mutex_unlock(&lock->mutex);
        return false;
    }

    tprio_t prio = get_holders_prio(*holders, holder);
    remove_holder(holders, holder);
    if (prio != lock->lprio) {
        set_prio(holder.thread, prio);
    }

    if (count_holders(lock->readers) == 0 && count_holders(lock->writers) == 0) {
        lock->lstate = FREE;
        pthread_cond_signal(&lock->cond);
    }

    lock->lprio = max_prio(get_max_prio(lock->readers),
                            get_max_prio(lock->writers));
    set_holders_prio(lock->readers, lock->lprio);
    set_holders_prio(lock->writers, lock->lprio);
    pthread_mutex_unlock(&lock->mutex);
    return true;
}

bool lock_destroy(lock_t *lock) {
    /*
     * Destroy the lock and release all resources.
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
    if (lock == NULL) {
        return false;
    }

    pthread_mutex_lock(&lock->mutex);
    while (lock->readers != NULL) {
        holder_t holder = *lock->readers;
        set_prio(holder.thread, holder.prio);
        remove_holder(&lock->readers, holder);
    }
    while (lock->writers != NULL) {
        holder_t holder = *lock->writers;
        set_prio(holder.thread, holder.prio);
        remove_holder(&lock->writers, holder);
    }
    lock->readers = NULL;
    lock->writers = NULL;
    lock->lprio = -9999;
    lock->lstate = FREE;
    pthread_cond_broadcast(&lock->cond);
    pthread_mutex_unlock(&lock->mutex);
    pthread_cond_destroy(&lock->cond);
    pthread_mutex_destroy(&lock->mutex);
    return true;
}
