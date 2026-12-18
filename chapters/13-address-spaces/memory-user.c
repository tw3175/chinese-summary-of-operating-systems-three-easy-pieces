#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <MiB>\n", argv[0]);
        return 1;
    }

    char *end;
    unsigned long input = strtoul(argv[1], &end, 10);

    if (argv[1][0] < '0' || argv[1][0] > '9' || *end || input == 0 || input > 1024) {
        fprintf(stderr, "Use 1-1024 MiB for this experiment\n");
        return 1;
    }

    size_t mb = input;
    size_t size = mb * 1024 * 1024;

    volatile unsigned char *p = malloc(size);

    if (p == NULL) {
        perror("malloc");
        return 1;
    }

    printf("PID: %d\n", getpid());
    printf("Allocated: %zu MiB\n", mb);
    fflush(stdout);

    while (1) {
        for (size_t i = 0; i < size; i++) {
            p[i] = 1;
        }

        sleep(1);
    }
}
