#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

void *worker(void *arg) {
    int *result = malloc(sizeof(int));

    if (result == NULL)
        return NULL;

    *result = 100;
    return result;
}

int main() {
    pthread_t p;
    void *retval;

    pthread_create(&p, NULL, worker, NULL);
    pthread_join(p, &retval);

    if (retval != NULL) {
        int *result = retval;
        printf("%d\n", *result);
        free(result);
    }

    return 0;
}
