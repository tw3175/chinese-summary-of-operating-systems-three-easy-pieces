#include <stdatomic.h>
#include <stdio.h>

// GCC / x86, 32-bit int
static int cas_x86(int *ptr, int old, int desired) {
    unsigned char ret;
    __asm__ __volatile__(
        "lock cmpxchgl %3, %1\n\t"
        "sete %0"
        : "=q"(ret), "+m"(*ptr), "+a"(old)
        : "r"(desired)
        : "cc", "memory");
    return ret;
}

int main(void) {
    int x = 0;
    atomic_int y = 0;
    for (int i = 0; i < 2; ++i) {
        int expected = 0;
        int a = cas_x86(&x, 0, 1);
        int b = atomic_compare_exchange_strong(&y, &expected, 1);
        printf("asm=%d C11=%d x=%d expected=%d\n", a, b, x, expected);
        if (a != 1-i || a != b || x != 1 || atomic_load(&y) != x || expected != i)
            return 1;
    }
    return 0;
}
