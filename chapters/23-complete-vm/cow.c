#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>

int main(void) {
    int x = 10;

    pid_t pid = fork();

    if (pid < 0) { perror("fork"); return 1; }
    if (pid == 0) {
        x = 20;
        printf("Child: x = %d, addr = %p\n",
               x, (void *)&x);
    } else if (pid > 0) {
        if (wait(NULL) == -1) { perror("wait"); return 1; }
        printf("Parent: x = %d, addr = %p\n",
               x, (void *)&x);
    }

    return 0;
}
