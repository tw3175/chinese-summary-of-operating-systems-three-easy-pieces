#include <stdio.h>
#include <pthread.h>

#define MAX 10

int buffer[MAX];
int fill = 0;
int use = 0;
int count = 0;

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

pthread_cond_t not_empty = PTHREAD_COND_INITIALIZER;
pthread_cond_t not_full = PTHREAD_COND_INITIALIZER;

void put(int value) {
    buffer[fill] = value;
    fill = (fill + 1) % MAX;
    count++;
}

int get(void) {
    int value = buffer[use];
    use = (use + 1) % MAX;
    count--;
    return value;
}

void *producer(void *arg) {
    for (int i = 0; i < 100; i++) {
        pthread_mutex_lock(&mutex);

        while (count == MAX)
            pthread_cond_wait(&not_full, &mutex);

        put(i);

        pthread_cond_signal(&not_empty);

        pthread_mutex_unlock(&mutex);
    }

    return NULL;
}

void *consumer(void *arg) {
    for (int i = 0; i < 100; i++) {
        pthread_mutex_lock(&mutex);

        while (count == 0)
            pthread_cond_wait(&not_empty, &mutex);

        int value = get();

        pthread_cond_signal(&not_full);

        pthread_mutex_unlock(&mutex);

        printf("%d\n", value);
    }

    return NULL;
}

int main(void) {
    pthread_t p, c;
    if (pthread_create(&p, NULL, producer, NULL) ||
        pthread_create(&c, NULL, consumer, NULL)) return 1;
    return pthread_join(p, NULL) || pthread_join(c, NULL);
}
