#include <stdio.h>
#include <stdlib.h>
#include <time.h>

enum { N = 100000 };
typedef struct Node { int value; struct Node *next; } Node;
int main(void) {
    for (int mode = 0; mode < 3; ++mode) {
        int *v = NULL;
        size_t cap = 0;
        Node *head = NULL, **tail = &head;
        clock_t start = clock();
        for (size_t i = 0; i < N; ++i) {
            if (mode == 2) {
                Node *n = malloc(sizeof *n);
                if (!n) return 1;
                *n = (Node){(int)i, NULL};
                *tail = n;
                tail = &n->next;
            } else {
                if (i == cap) {
                    cap = mode == 0 ? i + 1 : (cap ? cap * 2 : 1);
                    int *tmp = realloc(v, cap * sizeof *v);
                    if (!tmp) { free(v); return 1; }
                    v = tmp;
                }
                v[i] = (int)i;
            }
        }
        double ms = 1000.0 * (clock() - start) / CLOCKS_PER_SEC;
        long long sum = 0;
        if (v) for (int i = 0; i < N; ++i) sum += v[i];
        free(v);
        while (head) {
            Node *next = head->next;
            sum += head->value;
            free(head);
            head = next;
        }
        if (sum != (long long)N * (N - 1) / 2) return 2;
        printf("%s %.3f ms (sum=%lld)\n",
               mode == 0 ? "exact" : mode == 1 ? "double" : "list", ms, sum);
    }
    return 0;
}
