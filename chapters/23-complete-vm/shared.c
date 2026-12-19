#include <stdio.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>

int main(void) {
    int *x = mmap(NULL, sizeof(int),
                  PROT_READ | PROT_WRITE,
                  MAP_SHARED | MAP_ANONYMOUS,
                  -1, 0);

    if (x == MAP_FAILED)
        return 1;

    *x = 10;

    pid_t pid = fork();

    if (pid < 0) { perror("fork"); return 1; }
    if (pid == 0) {
        *x = 20;
        printf("Child: %d\n", *x);
    } else if (pid > 0) {
        if (wait(NULL) == -1) { perror("wait"); return 1; }
        printf("Parent: %d\n", *x);
    }

    munmap(x, sizeof(int));
    return 0;
}
