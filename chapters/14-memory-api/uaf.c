#include <stdio.h>
#include <stdlib.h>

int main() {
    int *data = malloc(100 * sizeof(int));

    if (data == NULL)
        return 1;

    data[0] = 123;

    free(data);

    printf("%d\n", data[0]);

    return 0;
}
