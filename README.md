# Assignment: Priority-Inheriting Reader-Writer Lock

## Overview

In this assignment you will implement a **reader-writer lock with priority inheritance** in C using POSIX threads (`pthreads`). The goal is to give you hands-on experience with three foundational concepts in concurrent systems: synchronization primitives, real-time scheduling, and priority inversion — and to understand how they interact in practice.

### Threads and Scheduling

A thread is an independent unit of execution within a process. On Linux, threads are scheduled by the kernel, which decides which thread runs on a CPU at any given moment. Each thread has a **scheduling policy** and a **priority**:

- **`SCHED_OTHER`** is the default time-sharing policy. All threads get roughly equal CPU time and priority values have no strict meaning.
- **`SCHED_FIFO`** is a real-time policy. The kernel always runs the highest-priority runnable thread. A lower-priority thread only gets CPU time when every higher-priority thread is blocked or sleeping. Priority values are integers — higher means more urgent.

This assignment uses `SCHED_FIFO`. Threads are assigned integer priorities (e.g. 25, 30, 50, 70) and the kernel schedules them strictly by that order.

### Mutual Exclusion and the Reader-Writer Problem

When multiple threads share data, uncontrolled concurrent access causes **data races** — corrupted reads and writes whose outcome depends on arbitrary scheduling. A **mutex** (mutual exclusion lock) solves this by ensuring only one thread accesses a critical section at a time.

A plain mutex is too restrictive for read-heavy workloads: if ten threads only want to *read* shared data, there is no conflict between them, yet a mutex forces them to run one at a time. The **reader-writer lock** refines this:

- **Multiple readers** may hold the lock simultaneously — they do not conflict with each other.
- **A writer** requires exclusive access — it must wait until all readers and any other writer have released the lock, and no new reader or writer may enter while it holds it.

This models many real systems: a database where reads vastly outnumber writes, a configuration store read by many threads but updated rarely, or a routing table consulted on every packet but modified only on network changes.

The state machine is simple:

```text
FREE  ──read──▶  READ  (multiple holders allowed)
FREE  ──write─▶  WRITE (exactly one holder)
READ  ──write─▶  blocked until all readers leave → FREE → WRITE
WRITE ──read──▶  blocked until writer leaves    → FREE → READ
WRITE ──write─▶  blocked until writer leaves    → FREE → WRITE
```

### Priority Inversion

Priority inversion is a subtle but serious problem in real-time systems. Consider three threads:

- **H** (high priority, e.g. 70) — needs the lock to do critical work
- **M** (medium priority, e.g. 50) — CPU-bound, does not use the lock
- **L** (low priority, e.g. 30) — currently holds the lock

Without intervention the sequence is:

1. L acquires the lock.
2. H tries to acquire — blocks, because L holds it.
3. M becomes runnable. Since M > L, the scheduler preempts L and runs M.
4. M runs indefinitely. L never gets CPU time. H never gets the lock.

High-priority H is effectively blocked by medium-priority M, which has nothing to do with the lock. This "inversion" of the intended priority order has caused real-world failures — most famously the 1997 Mars Pathfinder mission, which experienced repeated system resets due to priority inversion in its VxWorks scheduler.

### Priority Inheritance

The fix is **priority inheritance**: when a high-priority thread blocks on a lock, the lock temporarily raises all current holders to the waiter's priority. This ensures L can preempt M, complete its critical section, release the lock, and let H proceed.

```text
H (prio 70) blocks on lock held by L (prio 30)
  → L's priority is boosted to 70
  → L preempts M and runs
  → L finishes and unlocks
  → L's priority is restored to 30
  → H acquires the lock and runs
```

The boost must cascade: if multiple high-priority threads are waiting, the holder is raised to the maximum among all waiters. When the holder releases the lock, its priority is restored to what it was *before* it acquired the lock — the value stored at acquisition time.

### What You Will Build

This assignment is split into two parts:

**Part 1 — `holder.c`**: A singly-linked list that tracks which threads currently hold a lock and at what priority. This is supporting infrastructure: getting it right makes Part 2 straightforward.

**Part 2 — `lock.c`**: The reader-writer lock itself, built on top of the holder list and the provided scheduling helpers. You will implement blocking acquisition (with priority inheritance), non-blocking acquisition, release with priority restoration, and cleanup.

The provided `scheduling.c` wraps the Linux `pthread_setschedparam` / `pthread_getschedparam` API so you can get and set thread priorities without dealing with the raw POSIX interface. The provided `main.c` is a test harness that runs all correctness scenarios automatically and prints `PASS` / `FAIL` for each.

---

## Files

| File | Status | Description |
| ---- | ------ | ----------- |
| `scheduling.h` / `scheduling.c` | **Provided** | Thread scheduling helpers: `curr_thread()`, `get_prio()`, `set_prio()` |
| `holder.h` | **Provided** | Declaration of the `holder_t` linked-list node and its operations |
| `holder.c` | **Implement** | Linked-list of lock holders, with per-thread priority tracking |
| `lock.h` | **Provided** | Declaration of `lock_t` and the five lock operations |
| `lock.c` | **Implement** | The core reader-writer lock with priority inheritance |
| `main.c` | **Provided** | Test harness that spawns readers and writers at various priorities |
| `Makefile` | **Provided** | Builds all `.c` files into `target.out` |
| `Dockerfile` | **Provided** | Container for running the simulation (required for `SCHED_FIFO` privileges) |

---

## Data Structures

### `holder_t` (holder.h)

A singly-linked list node representing one thread that currently holds or is tracked by a lock.

```c
struct holder_t {
    pthread_t  thread;   // identity of the thread
    tprio_t    prio;     // priority at the time the thread acquired the lock
    holder_t  *next;
};
```

### `lock_t` (lock.h)

```c
typedef struct {
    lstate_t        lstate;   // FREE, READ, or WRITE
    tprio_t         lprio;    // highest priority among current holders
    holder_t       *readers;  // list of threads holding a read lock
    holder_t       *writers;  // list of threads holding a write lock
    pthread_cond_t  cond;     // used to block/wake waiting threads
    pthread_mutex_t mutex;    // protects all fields above
} lock_t;
```

---

## Part 1 — Implement `holder.c`

These are helper functions for managing the `holder_t` linked list. Each function's contract is described in the `TODO` comment inside the stub.

| Function | Points | Description |
| -------- | ------ | ----------- |
| `count_holders` | 5 | Return the length of the list |
| `exists_holder` | 5 | Return true if a thread is in the list |
| `insert_holder` | 10 | Allocate a node and prepend it |
| `remove_holder` | 10 | Find, unlink, and free the matching node |
| `get_max_prio` | 5 | Return the highest live thread priority in the list |
| `get_min_prio` | 5 | Return the lowest live thread priority in the list |
| `set_holders_prio` | 5 | Boost/restore all threads in the list to a given priority |
| `get_holders_prio` | 5 | Return the *stored* (original) priority of a specific thread |

---

## Part 2 — Implement `lock.c`

These are the five public lock operations. Each function's contract is described in the `TODO` comment inside the stub.

| Function | Points | Description |
| -------- | ------ | ----------- |
| `lock_create` | 5 | Initialize mutex, condvar, lists, and state |
| `lock` (READ path) | 15 | Block until no writers hold the lock; support priority inheritance |
| `lock` (WRITE path) | 15 | Block until no readers or writers hold the lock; support priority inheritance |
| `try_lock` | 5 | Non-blocking acquire — return false immediately if unavailable |
| `unlock` | 20 | Remove caller from holder list, restore priority, signal waiters |
| `lock_destroy` | 5 | Clean up all holders, broadcast to waiters, destroy primitives |

---

## Correctness Requirements

Your implementation must satisfy all of the following:

1. **Mutual exclusion for writers** — at most one writer holds the lock at a time.
2. **Read concurrency** — multiple readers may hold the lock simultaneously.
3. **Reader-writer exclusion** — no reader and writer hold the lock at the same time.
4. **No double acquisition** — a thread that already holds the lock cannot acquire it again (`lock` returns `false`).
5. **Priority inheritance** — while a thread is blocked waiting, if its priority exceeds the current lock priority (`lprio`), all current holders are boosted to the waiter's priority.
6. **Priority restoration** — when a thread releases a lock, its scheduling priority is restored to the value it had when it first acquired the lock.
7. **No memory leaks** — every `malloc` in `insert_holder` must be matched by a `free` in `remove_holder` or `lock_destroy`.

---

## Building and Running

### Prerequisites

You need Docker installed. The simulation requires `SCHED_FIFO` real-time scheduling, which requires elevated privileges only available inside the container.

### Step 1 — Build the Docker image

```bash
docker build -t rw-locks .
```

This copies your source files into the container and runs `make` automatically.

### Step 2 — Run the simulation

```bash
docker run --rm --privileged rw-locks
```

The `--privileged` flag grants the container the `CAP_SYS_NICE` capability needed to change thread scheduling priorities.

### Expected output (once fully implemented)

You should see interleaved output from four threads (two readers, two writers) that respects the locking rules. Readers run concurrently; writers run exclusively. Priority inheritance messages appear when a high-priority waiter boosts current holders. Example:

```text
initializing lock.
starting simulation.
setting reader priority - 30
reader acquiring lock...
reader acquired lock.
setting reader priority - 25
reader acquiring lock...
reader acquired lock.
added reader. - 2
setting writer priority - 50
writer acquiring lock...
inheriting prio - 50
...
```

### Rebuilding after changes

The Dockerfile copies source files at build time. After editing, rebuild the image:

```bash
docker build -t rw-locks . && docker run --rm --privileged rw-locks
```

Or build and run locally (Linux only, must run as root for `SCHED_FIFO`):

```bash
make
sudo ./target.out
```

---

## Tips

- Read `lock.h` and `holder.h` carefully before writing any code — all the types and macros you need (`isbadtype`, `max_prio`, `min_prio`) are defined there.
- `lock->mutex` must be held whenever you read or write any other field of `lock_t`. Release it only temporarily during `pthread_cond_wait` (which does so atomically).
- `pthread_cond_wait` can return spuriously — always re-check your condition in a `while` loop, not an `if`.
- `get_holders_prio` returns the *stored* priority from when the thread acquired the lock, not the current live priority. Use this in `unlock` to know what priority to restore to.
- Implement and test `holder.c` independently before moving to `lock.c`.
