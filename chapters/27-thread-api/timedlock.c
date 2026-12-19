#include <stdio.h>
#include <pthread.h>
#include <time.h>
#include <errno.h>
#include <unistd.h>

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void *worker(void *arg) {
    struct timespec deadline;

    clock_gettime(CLOCK_REALTIME, &deadline);

    deadline.tv_sec += 2;

    printf("Worker: waiting for lock\n");

    int rc = pthread_mutex_timedlock(&lock, &deadline);

    if (rc == 0) {
        printf("Worker: lock acquired\n");

        pthread_mutex_unlock(&lock);
    } else if (rc == ETIMEDOUT) {
        printf("Worker: timeout\n");
    }

    return NULL;
}

int main() {
    pthread_t p;

    pthread_mutex_lock(&lock);

    pthread_create(&p, NULL, worker, NULL);

    sleep(5);

    pthread_mutex_unlock(&lock);

    pthread_join(p, NULL);
    pthread_mutex_destroy(&lock);

    return 0;
}
