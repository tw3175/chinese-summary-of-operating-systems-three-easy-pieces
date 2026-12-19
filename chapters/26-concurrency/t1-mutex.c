#include <stdio.h>
#include <limits.h>
#include <stdlib.h>
#include <pthread.h>

int max;
int counter = 0;

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void *mythread(void *arg) {
    char *letter = arg;
    int i;

    printf("%s: begin [addr of i: %p]\n",
           letter, (void *)&i);

    for (i = 0; i < max; i++) {
        if (pthread_mutex_lock(&lock) != 0) abort();

        counter = counter + 1;

        if (pthread_mutex_unlock(&lock) != 0) abort();
    }

    printf("%s: done\n", letter);

    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s <loopcount>\n", argv[0]);
        return 1;
    }

    char *end;
    long n = strtol(argv[1], &end, 10);
    if (*end || n < 1 || n > INT_MAX / 2) {
        fprintf(stderr, "Expected 1..%d iterations\n", INT_MAX / 2);
        return 1;
    }
    max = (int)n;

    pthread_t p1, p2;

    if (pthread_create(&p1, NULL, mythread, "A") != 0) abort();
    if (pthread_create(&p2, NULL, mythread, "B") != 0) abort();

    if (pthread_join(p1, NULL) != 0) abort();
    if (pthread_join(p2, NULL) != 0) abort();

    printf("counter: %d\n", counter);
    printf("should: %d\n", max * 2);

    if (pthread_mutex_destroy(&lock) != 0) abort();

    return 0;
}
