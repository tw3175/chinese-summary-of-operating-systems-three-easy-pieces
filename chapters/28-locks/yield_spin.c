#include <stdio.h>
#include <sched.h>
#include <pthread.h>
#include <stdatomic.h>

atomic_int flag = 0;

int counter = 0;

void lock(void) {
    while (atomic_exchange(&flag, 1) == 1)
        sched_yield();
}

void unlock(void) {
    atomic_store(&flag, 0);
}

void *worker(void *arg) {
    for (int i = 0; i < 1000000; i++) {
        lock();
        counter++;
        unlock();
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
