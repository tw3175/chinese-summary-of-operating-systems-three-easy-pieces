#include <stdio.h>
#include <pthread.h>
#include <stdatomic.h>

// Deliberate data race: undefined behavior. No performance baseline.
volatile int counter = 0;

void *worker(void *arg) {
    for (int i = 0; i < 1000000; i++) {
        counter++;
    }

    return NULL;
}

int main(void) {
    pthread_t p1, p2;

    pthread_create(&p1, NULL, worker, NULL);
    pthread_create(&p2, NULL, worker, NULL);

    pthread_join(p1, NULL);
    pthread_join(p2, NULL);

    printf("counter = %d\n", counter);

    return 0;
}
