#include <stdio.h>
#include <pthread.h>

void *mythread(void *arg) {
    printf("%s\n", (char *)arg);
    return NULL;
}

int main() {
    pthread_t p1, p2;

    printf("main: begin\n");

    if (pthread_create(&p1, NULL, mythread, "A") != 0) return 1;
    if (pthread_create(&p2, NULL, mythread, "B") != 0) return 1;

    if (pthread_join(p1, NULL) != 0) return 1;
    if (pthread_join(p2, NULL) != 0) return 1;

    printf("main: end\n");

    return 0;
}
