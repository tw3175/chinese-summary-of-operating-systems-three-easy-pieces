#include <stdio.h>

int main(void) {
    unsigned int base = 32768;
    unsigned int bounds = 16384;
    unsigned int va;

    printf("Enter virtual address: ");

    if (scanf("%u", &va) != 1)
        return 1;

    if (va >= bounds) {
        printf("Protection Fault!\n");
    } else {
        unsigned int pa = base + va;
        printf("Physical Address: %u\n", pa);
    }

    return 0;
}
