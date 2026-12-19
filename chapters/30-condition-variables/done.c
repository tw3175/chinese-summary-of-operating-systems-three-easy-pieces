#include <stdio.h>
#include <pthread.h>

int done = 0;

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t cond = PTHREAD_COND_INITIALIZER;

void *child(void *arg) {
    printf("child\n");

    pthread_mutex_lock(&mutex);

    done = 1;
    pthread_cond_signal(&cond);

    pthread_mutex_unlock(&mutex);

    return NULL;
}

int main(void) {
    pthread_t p;

    printf("parent: begin\n");

    pthread_create(&p, NULL, child, NULL);

    pthread_mutex_lock(&mutex);

    while (done == 0) {
        pthread_cond_wait(&cond, &mutex);
    }

    pthread_mutex_unlock(&mutex);

    printf("parent: end\n");

    pthread_join(p, NULL);

    return 0;
}
