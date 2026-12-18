#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

typedef struct {
    int *data;
    size_t size;
    size_t capacity;
} Vector;

void init(Vector *v) {
    v->data = NULL;
    v->size = 0;
    v->capacity = 0;
}

int push_back(Vector *v, int value) {
    if (v->size == v->capacity) {

        if (v->capacity > SIZE_MAX / sizeof *v->data / 2)
            return 0;
        size_t new_capacity;

        if (v->capacity == 0)
            new_capacity = 1;
        else
            new_capacity = v->capacity * 2;

        int *tmp = realloc(
            v->data,
            new_capacity * sizeof(int)
        );

        if (tmp == NULL)
            return 0;

        v->data = tmp;
        v->capacity = new_capacity;
    }

    v->data[v->size] = value;
    v->size++;

    return 1;
}

void destroy(Vector *v) {
    free(v->data);

    v->data = NULL;
    v->size = 0;
    v->capacity = 0;
}

int main() {
    Vector v;
    init(&v);

    for (int i = 0; i < 10; i++) {

        if (!push_back(&v, i)) {
            destroy(&v);
            return 1;
        }

        printf("size=%zu capacity=%zu\n",
               v.size, v.capacity);
    }

    destroy(&v);

    return 0;
}
