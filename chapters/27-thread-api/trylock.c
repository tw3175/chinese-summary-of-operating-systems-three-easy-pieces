#include <stdio.h>
#include <pthread.h>
#include <errno.h>

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void *worker(void *arg) {
    int rc = pthread_mutex_trylock(&lock);

    if (rc == 0) {
        printf("Worker: lock acquired\n");

        pthread_mutex_unlock(&lock);
    } else if (rc == EBUSY) {
        printf("Worker: lock is busy\n");
    }

    return NULL;
}

int main() {
    pthread_t p;

    pthread_mutex_lock(&lock);

    pthread_create(&p, NULL, worker, NULL);
    pthread_join(p, NULL);

    pthread_mutex_unlock(&lock);
    pthread_mutex_destroy(&lock);

    return 0;
}
