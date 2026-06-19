#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <errno.h>
#include <sched.h>
#include <sys/wait.h>

// CLOCK_MONOTONIC give ns resolution. gettimeofday() is only microsecond precise.
// O2 flag inlines this function so there is no function call overhead.
static inline long long now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

// probe_time() measures how precisely the clock can tell time.
// Essentially, here I am trying to find the smallest non-zero gap between successive reads of the clock.
static void probe_timer(void) {
    long long min_delta = (long long)1e18;
    long long prev = now_ns();
    for (int i = 0; i < 10000; i++) {
        long long t = now_ns();
        long long d = t - prev;
        if (d > 0 && d < min_delta) min_delta = d;
        prev = t;
    }
    printf("Timer Resolution:\n");
    printf("  Smallest delta : %lld ns\n\n", min_delta);
}

// A 0-byte read is used so that the measured time is almost entirely user-kernel switch overhead(trap instruction, privilege level change, register save and return)
static void measure_syscall(int n) {
    int fd = open("/dev/null", O_RDONLY);
    if (fd < 0) { perror("open /dev/null"); exit(1); }

    char buf[1];
    long long t0 = now_ns();
    for (int i = 0; i < n; i++) {
        int r = read(fd, buf, 0);
        (void)r;
    }
    long long t1 = now_ns();
    close(fd);

    double per_call_ns = (double)(t1 - t0) / n;
    printf("System Call Cost\n");
    printf("  Iterations  : %d\n",       n);
    printf("  Total time  : %.2f µs\n",  (double)(t1 - t0) / 1000.0);
    printf("  Per syscall : %.2f ns  (%.3f µs)\n\n",
           per_call_ns, per_call_ns / 1000.0);
}

// CPU affinity - pin calling process to one core.
// A multicore machine can run both processes in parallel on different cores, which is not a context switch.
// This requires CAP_SYS_NICE (sudo)
static void pin_to_cpu(int cpu) {
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    if (sched_setaffinity(0, sizeof(set), &set) < 0) {
        fprintf(stderr,
            "Warning: sched_setaffinity failed (%s)\n"
            "         Both processes may run on different cores.\n"
            "         Context switch numbers will be unreliable.\n"
            "         Re-run with sudo.\n\n",
            strerror(errno));
    }
}


static void measure_context_switch(int n) {
    int p1[2], p2[2];
    if (pipe(p1) < 0 || pipe(p2) < 0) { perror("pipe"); exit(1); }

    pid_t child = fork();
    if (child < 0) { perror("fork"); exit(1); }

    if (child == 0) {
        // Child (process B)
        pin_to_cpu(0);
        close(p1[1]); close(p2[0]);

        char buf;
        for (int i = 0; i < n; i++) {
            if (read(p1[0],  &buf, 1) != 1) { perror("child read");  exit(1); }
            if (write(p2[1], &buf, 1) != 1) { perror("child write"); exit(1); }
        }
        close(p1[0]); close(p2[1]);
        exit(0);

    } else {
        // Parent (process A)
        pin_to_cpu(0);
        close(p1[0]); close(p2[1]);

        char buf = 'x';
        long long t0 = now_ns();
        for (int i = 0; i < n; i++) {
            if (write(p1[1], &buf, 1) != 1) { perror("parent write"); exit(1); }
            if (read(p2[0],  &buf, 1) != 1) { perror("parent read");  exit(1); }
        }
        long long t1 = now_ns();

        close(p1[1]); close(p2[0]);

        int status;
        wait(&status);
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
            fprintf(stderr, "Child exited abnormally (status %d)\n", status);

        double per_rt_us  = (double)(t1 - t0) / n / 1000.0;
        double per_sw_us  = per_rt_us / 2.0;

        printf("Context Switch Cost\n");
        printf("  Round trips        : %d\n", n);
        printf("  Total time         : %.2f µs\n", (double)(t1 - t0) / 1000.0);
        printf("  Per round trip     : %.2f µs\n", per_rt_us);
        printf("  Per context switch : %.2f µs  (%.0f ns)\n\n", per_sw_us, per_sw_us * 1000.0);
    }
}

int main(int argc, char *argv[]) {
    int syscall_n = (argc >= 2) ? atoi(argv[1]) : 2000000;
    int ctxsw_n   = (argc >= 3) ? atoi(argv[2]) : 100000;

    printf("\nSyscall & Context Switch Costs - Benchmark\n");
    printf("-------------------------------------------\n\n");

    probe_timer();
    measure_syscall(syscall_n);
    measure_context_switch(ctxsw_n);

    return 0;
}

