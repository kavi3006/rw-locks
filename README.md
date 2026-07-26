# Priority-Inheriting Reader–Writer Lock

A C implementation of a POSIX thread–based reader–writer lock with priority inheritance. The project demonstrates concurrent synchronization, real-time thread scheduling, and priority inversion handling using Linux `SCHED_FIFO` scheduling. It supports concurrent readers, exclusive writer access, and automatic priority inheritance to reduce priority inversion.

The project includes a self-contained test suite covering the locking rules, invalid operations, and priority-inheritance behavior.

## Features

- Concurrent shared access for readers
- Exclusive access for writers
- Blocking (`lock`) and non-blocking (`try_lock`) acquisition
- Double-acquisition and non-holder unlock protection
- Priority inheritance for current lock holders
- Priority restoration when a holder releases the lock
- POSIX threads, mutexes, condition variables, and `SCHED_FIFO`

## How it works

The lock tracks its current state (`FREE`, `READ`, or `WRITE`) and maintains linked lists of active readers and writers. Each holder records its original scheduling priority.

When a thread cannot acquire the lock, its priority is compared with the highest priority currently associated with the lock. If it is higher, every current holder is boosted to that priority. This prevents a medium-priority CPU-bound thread from delaying a low-priority holder that a high-priority waiter depends on.

Once a holder releases the lock, its original priority is restored and the priority inherited by any remaining holders is recalculated.

```mermaid
flowchart TD
    A[Thread requests READ/WRITE]
    A --> B{Lock available?}
    B -->|Yes| C[Acquire lock]
    B -->|No| D[Wait on condition variable]
    D --> E{Higher priority than holder?}
    E -->|Yes| F[Boost holder priority]
    E -->|No| G[Continue waiting]
    C --> H[Unlock]
    H --> I[Restore original priority]
```

## Requirements

- Docker (recommended), or
- Linux with GCC, Make, and permissions to use real-time `SCHED_FIFO` scheduling

Priority inheritance is exercised using real-time priorities. Docker is the most reliable way to run the complete suite because the container can be granted the required scheduling capability.

## Quick Start

Build the image:

```bash
docker build -t rw-locks .
```

Run the test suite:

```bash
docker run --rm --privileged rw-locks
```

The `--privileged` flag enables the real-time scheduling operations used by the priority-inheritance tests.

### Run locally

On Linux, build with:

```bash
make
```

Then run with the privileges required for `SCHED_FIFO`:

```bash
sudo ./target.out
```

Useful development commands:

```bash
make lint
make format
make clean
```

## Expected output

The test executable prints a `PASS` or `FAIL` result for each scenario. A successful run follows this shape:

```text
=== rw-lock test suite ===

--- Test: concurrent readers ---
  PASS  lock_create succeeds
  PASS  both readers acquired concurrently

--- Test: writer exclusion ---
  PASS  try_lock(READ)  fails while WRITE held
  PASS  try_lock(WRITE) fails while WRITE held

--- Test: priority inheritance ---
  PASS  reader priority boosted to writer's priority (70)
  PASS  priority inheritance completed without deadlock

--- Test: integration (2 readers + 2 writers) ---
  PASS  integration test completed without deadlock
  PASS  lock_destroy succeeds

=== done ===
```

## API

`lock.h` exposes the lock interface:

```c
bool lock_create(lock_t *lock);
bool lock(lock_t *lock, lstate_t mode);
bool try_lock(lock_t *lock, lstate_t mode);
bool unlock(lock_t *lock);
bool lock_destroy(lock_t *lock);
```

Use `READ` for shared access and `WRITE` for exclusive access.

```c
lock_t lock;

if (!lock_create(&lock)) {
    /* handle initialization failure */
}

if (lock(&lock, READ)) {
    /* safely read shared state */
    unlock(&lock);
}

lock_destroy(&lock);
```

`lock()` waits until the requested mode can be granted. `try_lock()` returns immediately if it cannot. A thread cannot acquire the same lock more than once and only a current holder may release it.

## Test coverage

Running `target.out` verifies:

- initialization validation
- simultaneous reader acquisition
- reader/writer exclusion and writer exclusivity
- free-lock behavior of `try_lock`
- double-acquisition rejection
- rejection of unlocks by non-holders
- priority inheritance and restoration flow
- a mixed reader/writer integration scenario

## Project layout

```text
.
├── Dockerfile
├── Makefile
├── README.md
├── holder.c
├── holder.h
├── lock.c
├── lock.h
├── scheduling.c
├── scheduling.h
└── main.c
```

## Limitations

This is a systems-learning implementation rather than a drop-in replacement for `pthread_rwlock_t`. In particular, its scheduling behavior depends on platform support and privileges for `SCHED_FIFO`; the priority-inheritance behavior should be validated in the provided Linux container.
