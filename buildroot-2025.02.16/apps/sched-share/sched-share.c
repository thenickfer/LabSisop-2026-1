#include <stdio.h>
#include <stdint.h>
#include <unistd.h>
#include <time.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <errno.h>
#include <stdlib.h>

#define MS_TO_NS(ms) ((uint64_t)(ms) * 1000000ULL)

static long long now_ns(clockid_t clock)
{
    struct timespec ts;
    clock_gettime(clock, &ts);
    return ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

static void burn(int ms)
{
    long long start = now_ns(CLOCK_THREAD_CPUTIME_ID);

    while (now_ns(CLOCK_THREAD_CPUTIME_ID) - start < (long long)MS_TO_NS(ms)) {
        volatile int x = 0;

        for (int i = 0; i < 1000; i++)
            x++;
    }
}

int main(void)
{
    int nice_values[] = {-5, 0, 5};

    for (int i = 0; i < 3; i++) {
        pid_t pid = fork();

        if (pid < 0) {
            perror("fork");
            exit(EXIT_FAILURE);
        }

        if (pid == 0) {
            int value = nice_values[i];

            if (setpriority(PRIO_PROCESS, 0, value) == -1) {
                perror("setpriority");
                exit(EXIT_FAILURE);
            }

            errno = 0;
            int current = getpriority(PRIO_PROCESS, 0);

            if (errno != 0) {
                perror("getpriority");
                exit(EXIT_FAILURE);
            }

            printf(
                "Filho PID %d: nice = %d\n",
                getpid(),
                current
            );

            long long wall_start = now_ns(CLOCK_MONOTONIC);
            long long cpu_start = now_ns(CLOCK_PROCESS_CPUTIME_ID);

            while (1) {
                burn(10);

                long long wall_now = now_ns(CLOCK_MONOTONIC);

                if (wall_now - wall_start >= (long long)MS_TO_NS(1000)) {
                    long long cpu_now =
                        now_ns(CLOCK_PROCESS_CPUTIME_ID);

                    long long wall_elapsed = wall_now - wall_start;
                    long long cpu_elapsed = cpu_now - cpu_start;

                    double cpu_percentage =
                        100.0 * cpu_elapsed / wall_elapsed;

                    errno = 0;
                    current = getpriority(PRIO_PROCESS, 0);

                    if (errno != 0) {
                        perror("getpriority");
                        exit(EXIT_FAILURE);
                    }

                    printf(
                        "[nice=%d] PID %d: %.2f%% de CPU\n",
                        current,
                        getpid(),
                        cpu_percentage
                    );

                    fflush(stdout);

                    wall_start = wall_now;
                    cpu_start = cpu_now;
                }
            }

            exit(EXIT_SUCCESS);
        }
    }

    for (int i = 0; i < 3; i++) {
        wait(NULL);
    }

    return 0;
}