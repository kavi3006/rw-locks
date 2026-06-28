/* main.c */

#include <lock.h>
#include <pthread.h>
#include <scheduling.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define CHECK(cond, label) printf("  %s  %s\n", (cond) ? "PASS" : "FAIL", (label))

/* ------------------------------------------------------------------ *
 * Generic helper thread: set priority → acquire → signal → wait →    *
 * unlock. Either semaphore pointer may be NULL to skip that step.     *
 * ------------------------------------------------------------------ */
typedef struct {
    lock_t  *lk;
    lstate_t type;
    int      prio;    /* scheduling priority; <=0 to skip set_prio */
    sem_t   *held;    /* posted after lock acquired                 */
    sem_t   *release; /* waited on before unlock                    */
} hold_args_t;

static void *hold_thread(void *arg) {
    hold_args_t *a = (hold_args_t *)arg;
    if (a->prio > 0)
        set_prio(curr_thread(), (tprio_t)a->prio);
    lock(a->lk, a->type);
    if (a->held)
        sem_post(a->held);
    if (a->release)
        sem_wait(a->release);
    unlock(a->lk);
    return NULL;
}

/* ------------------------------------------------------------------ *
 * Test 1: lock_create(NULL) must return false                        *
 * ------------------------------------------------------------------ */
static void test_null_create(void) {
    printf("\n--- Test: lock_create(NULL) ---\n");
    CHECK(lock_create(NULL) == false, "lock_create(NULL) returns false");
}

/* ------------------------------------------------------------------ *
 * Test 2: two readers acquire simultaneously                          *
 * ------------------------------------------------------------------ */
static void test_concurrent_readers(void) {
    printf("\n--- Test: concurrent readers ---\n");
    lock_t lk;
    sem_t  h1, h2, r1, r2;
    sem_init(&h1, 0, 0);
    sem_init(&h2, 0, 0);
    sem_init(&r1, 0, 0);
    sem_init(&r2, 0, 0);

    CHECK(lock_create(&lk) == true, "lock_create succeeds");

    hold_args_t a1 = {&lk, READ, 0, &h1, &r1};
    hold_args_t a2 = {&lk, READ, 0, &h2, &r2};
    pthread_t   t1, t2;
    pthread_create(&t1, NULL, hold_thread, &a1);
    pthread_create(&t2, NULL, hold_thread, &a2);

    /* Both sem_wait calls return only once each reader holds the lock */
    sem_wait(&h1);
    sem_wait(&h2);
    CHECK(true, "both readers acquired concurrently");

    sem_post(&r1);
    sem_post(&r2);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    CHECK(lock_destroy(&lk) == true, "lock_destroy succeeds");
    sem_destroy(&h1);
    sem_destroy(&h2);
    sem_destroy(&r1);
    sem_destroy(&r2);
}

/* ------------------------------------------------------------------ *
 * Test 3: no reader or writer may enter while a writer holds          *
 * ------------------------------------------------------------------ */
static void test_writer_exclusion(void) {
    printf("\n--- Test: writer exclusion ---\n");
    lock_t lk;
    sem_t  held, release;
    sem_init(&held, 0, 0);
    sem_init(&release, 0, 0);
    lock_create(&lk);

    hold_args_t a = {&lk, WRITE, 0, &held, &release};
    pthread_t   t;
    pthread_create(&t, NULL, hold_thread, &a);
    sem_wait(&held); /* t now holds the write lock */

    CHECK(try_lock(&lk, READ) == false, "try_lock(READ)  fails while WRITE held");
    CHECK(try_lock(&lk, WRITE) == false, "try_lock(WRITE) fails while WRITE held");

    sem_post(&release);
    pthread_join(t, NULL);
    lock_destroy(&lk);
    sem_destroy(&held);
    sem_destroy(&release);
}

/* ------------------------------------------------------------------ *
 * Test 4: while a reader holds — second reader may enter, writer may *
 * not                                                                  *
 * ------------------------------------------------------------------ */
static void test_reader_holds(void) {
    printf("\n--- Test: reader holds ---\n");
    lock_t lk;
    sem_t  held, release;
    sem_init(&held, 0, 0);
    sem_init(&release, 0, 0);
    lock_create(&lk);

    hold_args_t a = {&lk, READ, 0, &held, &release};
    pthread_t   t;
    pthread_create(&t, NULL, hold_thread, &a);
    sem_wait(&held); /* t now holds a read lock */

    /* Main acquires a second read lock (different thread context) */
    bool got = try_lock(&lk, READ);
    CHECK(got == true, "try_lock(READ)  succeeds while READ held");
    if (got)
        unlock(&lk);

    CHECK(try_lock(&lk, WRITE) == false, "try_lock(WRITE) fails while READ held");

    sem_post(&release);
    pthread_join(t, NULL);
    lock_destroy(&lk);
    sem_destroy(&held);
    sem_destroy(&release);
}

/* ------------------------------------------------------------------ *
 * Test 5: try_lock on a completely FREE lock                          *
 * ------------------------------------------------------------------ */
static void test_try_lock_free(void) {
    printf("\n--- Test: try_lock on FREE lock ---\n");
    lock_t lk;
    lock_create(&lk);

    CHECK(try_lock(&lk, READ) == true, "try_lock(READ)  succeeds on FREE lock");
    unlock(&lk);
    CHECK(try_lock(&lk, WRITE) == true, "try_lock(WRITE) succeeds on FREE lock");
    unlock(&lk);

    lock_destroy(&lk);
}

/* ------------------------------------------------------------------ *
 * Test 6: same thread cannot acquire the lock it already holds        *
 *                                                                      *
 * NOTE: if the double-acquisition guard is missing, the second lock() *
 * will wait forever for itself — this test will hang.                 *
 * ------------------------------------------------------------------ */
typedef struct {
    lock_t *lk;
    bool    second;
} double_args_t;

static void *double_acquire_thread(void *arg) {
    double_args_t *a = (double_args_t *)arg;
    lock(a->lk, WRITE);
    a->second = lock(a->lk, WRITE); /* must return false, not block */
    unlock(a->lk);
    return NULL;
}

static void test_double_acquire(void) {
    printf("\n--- Test: double acquisition ---\n");
    lock_t lk;
    lock_create(&lk);

    double_args_t a = {&lk, true};
    pthread_t     t;
    pthread_create(&t, NULL, double_acquire_thread, &a);
    pthread_join(t, NULL);

    CHECK(a.second == false, "second lock() by same thread returns false");
    lock_destroy(&lk);
}

/* ------------------------------------------------------------------ *
 * Test 7: unlock() by a thread that never acquired the lock           *
 * ------------------------------------------------------------------ */
static void *non_holder_unlock(void *arg) {
    bool *result = malloc(sizeof(bool));
    *result      = unlock((lock_t *)arg);
    return result;
}

static void test_unlock_non_holder(void) {
    printf("\n--- Test: unlock by non-holder ---\n");
    lock_t lk;
    sem_t  held, release;
    sem_init(&held, 0, 0);
    sem_init(&release, 0, 0);
    lock_create(&lk);

    hold_args_t ha = {&lk, WRITE, 0, &held, &release};
    pthread_t   holder;
    pthread_create(&holder, NULL, hold_thread, &ha);
    sem_wait(&held); /* holder owns the write lock */

    bool     *result;
    pthread_t intruder;
    pthread_create(&intruder, NULL, non_holder_unlock, &lk);
    pthread_join(intruder, (void **)&result);
    CHECK(*result == false, "unlock() by non-holder returns false");
    free(result);

    sem_post(&release);
    pthread_join(holder, NULL);
    lock_destroy(&lk);
    sem_destroy(&held);
    sem_destroy(&release);
}

/* ------------------------------------------------------------------ *
 * Test 8: priority inheritance                                         *
 *                                                                      *
 * A low-priority reader holds the lock. A high-priority writer then   *
 * blocks on it. The implementation must boost the reader to the       *
 * writer's priority (requires --privileged Docker run for SCHED_FIFO).*
 * ------------------------------------------------------------------ */
static void test_priority_inheritance(void) {
    printf("\n--- Test: priority inheritance ---\n");
    lock_t lk;
    sem_t  reader_holds, release;
    sem_init(&reader_holds, 0, 0);
    sem_init(&release, 0, 0);
    lock_create(&lk);

    hold_args_t ra = {&lk, READ, 30, &reader_holds, &release};
    pthread_t   rt;
    pthread_create(&rt, NULL, hold_thread, &ra);
    sem_wait(&reader_holds); /* reader is holding */

    /* Writer (prio 70) blocks on the read lock, triggering inheritance */
    hold_args_t wa = {&lk, WRITE, 70, NULL, NULL};
    pthread_t   wt;
    pthread_create(&wt, NULL, hold_thread, &wa);
    sleep(1); /* let writer block and inheritance apply */

    tprio_t boosted = get_prio(rt);
    CHECK(boosted == 70, "reader priority boosted to writer's priority (70)");

    sem_post(&release);
    pthread_join(rt, NULL);
    pthread_join(wt, NULL);
    CHECK(true, "priority inheritance completed without deadlock");

    lock_destroy(&lk);
    sem_destroy(&reader_holds);
    sem_destroy(&release);
}

/* ------------------------------------------------------------------ *
 * Test 9: integration — 2 readers + 2 writers with mixed priorities  *
 * ------------------------------------------------------------------ */
static lock_t rwlock;

static void *reader(void *prio) {
    tprio_t p = (tprio_t)(intptr_t)prio;
    if (set_prio(curr_thread(), p) != p)
        return NULL;
    CHECK(lock(&rwlock, READ) == true, "reader acquired lock");
    sleep(2);
    CHECK(unlock(&rwlock) == true, "reader released lock");
    return NULL;
}

static void *writer(void *prio) {
    tprio_t p = (tprio_t)(intptr_t)prio;
    if (set_prio(curr_thread(), p) != p)
        return NULL;
    CHECK(lock(&rwlock, WRITE) == true, "writer acquired lock");
    sleep(2);
    CHECK(unlock(&rwlock) == true, "writer released lock");
    return NULL;
}

static void test_integration(void) {
    printf("\n--- Test: integration (2 readers + 2 writers) ---\n");
    lock_create(&rwlock);

    pthread_t r1, r2, w1, w2;
    pthread_create(&r1, NULL, reader, (void *)(intptr_t)30);
    pthread_create(&r2, NULL, reader, (void *)(intptr_t)25);
    pthread_create(&w1, NULL, writer, (void *)(intptr_t)50);
    pthread_create(&w2, NULL, writer, (void *)(intptr_t)70);

    pthread_join(r1, NULL);
    pthread_join(r2, NULL);
    pthread_join(w1, NULL);
    pthread_join(w2, NULL);

    CHECK(true, "integration test completed without deadlock");
    CHECK(lock_destroy(&rwlock) == true, "lock_destroy succeeds");
}

/* ------------------------------------------------------------------ */
int main(void) {
    printf("=== rw-lock test suite ===\n");

    test_null_create();
    test_concurrent_readers();
    test_writer_exclusion();
    test_reader_holds();
    test_try_lock_free();
    test_double_acquire();
    test_unlock_non_holder();
    test_priority_inheritance();
    test_integration();

    printf("\n=== done ===\n");
    return EXIT_SUCCESS;
}
