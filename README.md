# nsbench

A small C microbenchmark for measuring:

- Linux system call overhead
- Process context-switch latency
- Timer resolution

The benchmark uses:

- `clock_gettime(CLOCK_MONOTONIC)`
- 0-byte `read()` syscalls on `/dev/null`
- pipe ping-pong between parent/child processes

The goal is to measure low-level kernel transition and scheduling costs with minimal overhead.

---

## Build

```bash
make build
```

## Run

```bash
make run
```

## Clean

```bash
make clean
```

## Notes

### System Call Benchmark

A 0-byte `read()` on `/dev/null` is used so the measured time is dominated by:

* user - kernel transition
* privilege level switch
* kernel entry/exit overhead

rather than actual I/O work.

---

### Context Switch Benchmark

Context-switch latency is measured using:

* two pipes
* a parent process
* a child process

Each process alternates blocking reads/writes, forcing the scheduler to switch execution contexts.

---

### CPU Affinity

Both processes are pinned to the same CPU core using `sched_setaffinity()`.

Without CPU pinning:

* the scheduler may run both processes on different cores
* measurements become unreliable
* the benchmark may measure parallel execution instead of true context-switch cost

On some systems this may require elevated privileges.


## Requirements

* Linux
* GCC or Clang
* POSIX APIs
