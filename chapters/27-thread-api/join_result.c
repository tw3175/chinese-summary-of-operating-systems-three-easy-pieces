#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

typedef struct {
    int a;
    int b;
} myarg_t;

typedef struct {
    int x;
    int y;
} myret_t;

void *mythread(void *arg) {
    myarg_t *args = arg;

    printf("args %d %d\n", args->a, args->b);

    myret_t *rvals = malloc(sizeof(myret_t));
    if (!rvals) return NULL;

    rvals->x = 1;
    rvals->y = 2;

    return rvals;
}

int main(void) {
    pthread_t p;
    myarg_t args = {10, 20};
    void *result;

    if (pthread_create(&p, NULL, mythread, &args) != 0)
        return 1;

    if (pthread_join(p, &result) != 0)
        return 1;

    if (!result) return 1;
    myret_t *rvals = result;

    printf("returned %d %d\n", rvals->x, rvals->y);

    free(rvals);

    return 0;
}
