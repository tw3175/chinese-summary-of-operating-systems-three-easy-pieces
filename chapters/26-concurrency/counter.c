#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>

#if defined(ATOMIC)
static atomic_int counter;
#elif defined(MUTEX)
static int counter;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
#else
// Intentional data race for the exercise: undefined behavior in C.
static volatile int counter;
#endif

static void *worker(void *arg) {
    (void)arg;
    for (int i = 0; i < 10000000; ++i) {
#if defined(ATOMIC)
        atomic_fetch_add(&counter, 1);
#elif defined(MUTEX)
        if (pthread_mutex_lock(&lock)) abort();
        ++counter;
        if (pthread_mutex_unlock(&lock)) abort();
#else
        ++counter;
#endif
    }
    return NULL;
}

int main(void) {
    pthread_t t[2];
    for (int i = 0; i < 2; ++i)
        if (pthread_create(&t[i], NULL, worker, NULL)) return 1;
    for (int i = 0; i < 2; ++i)
        if (pthread_join(t[i], NULL)) return 1;
    printf("counter = %d\n", (int)counter);
#ifdef MUTEX
    pthread_mutex_destroy(&lock);
#endif
    return 0;
}
