#include <stdio.h>
#include <pthread.h>

int ready = 0;

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t cond = PTHREAD_COND_INITIALIZER;

void *worker(void *arg) {

    pthread_mutex_lock(&lock);

    while (ready == 0) {
        pthread_cond_wait(&cond, &lock);
    }

    printf("Worker: data is ready!\n");

    pthread_mutex_unlock(&lock);

    return NULL;
}

int main() {
    pthread_t p;

    pthread_create(&p, NULL, worker, NULL);

    pthread_mutex_lock(&lock);

    ready = 1;
    pthread_cond_signal(&cond);

    pthread_mutex_unlock(&lock);

    pthread_join(p, NULL);

    pthread_cond_destroy(&cond);
    pthread_mutex_destroy(&lock);

    return 0;
}
