#include <stdio.h>
#include <pthread.h>

typedef struct {
    int a;
    int b;
} myarg_t;

void *worker(void *arg) {
    myarg_t *data = (myarg_t *)arg;

    printf("%d\n", data->a);
    printf("%d\n", data->b);

    return NULL;
}

int main() {
    pthread_t p;
    myarg_t args = {10, 20};

    pthread_create(&p, NULL, worker, &args);
    pthread_join(p, NULL);

    return 0;
}
