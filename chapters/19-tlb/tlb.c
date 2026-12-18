#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr,
                "Usage: %s <pages> <trials>\n",
                argv[0]);
        return 1;
    }

    char *tail;
    long pages = strtol(argv[1], &tail, 10);
    if (*tail || pages <= 0 || pages > INT_MAX) return 1;
    long trials = strtol(argv[2], &tail, 10);
    if (*tail || trials <= 0 || trials > INT_MAX) return 1;

    long page_size = sysconf(_SC_PAGESIZE);

    if (page_size <= 0 || (size_t)pages > SIZE_MAX / (size_t)page_size)
        return 1;

    size_t jump = page_size / sizeof(unsigned int);
    size_t length = (size_t)pages * jump;

    volatile unsigned int *a =
        calloc(length, sizeof(unsigned int));

    if (a == NULL)
        return 1;

    // Initialize one element per page
    for (size_t i = 0; i < length; i += jump)
        a[i] = 1;

    struct timespec start, end;

    clock_gettime(CLOCK_MONOTONIC, &start);

    for (int t = 0; t < trials; t++) {
        for (size_t i = 0; i < length; i += jump) {
            a[i] += 1;
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end);

    double elapsed =
        (end.tv_sec - start.tv_sec) * 1e9
        + (end.tv_nsec - start.tv_nsec);

    double average =
        elapsed / ((double)pages * trials);

    printf("%ld,%.3f\n", pages, average);

    free((void *)a);

    return 0;
}
