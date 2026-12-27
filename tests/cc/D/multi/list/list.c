#include "list.h"
#include "rt.h"

int list_allocations;
const char list_name[] = "linked list";

/* util.c has its own helper: internal linkage keeps them apart */
static int helper(void) {
    return 1;
}

struct item *list_push(struct item *head, int value) {
    struct item *it = malloc(sizeof *it);
    it->value = value;
    it->next = head;
    list_allocations += helper();
    return it;
}

int list_count(const struct item *head) {
    int n = 0;
    for (; head; head = head->next)
        n++;
    return n;
}

int list_reduce(const struct item *head, reducer f, int init) {
    for (; head; head = head->next)
        init = f(init, head->value);
    return init;
}

void list_print(const struct item *head) {
    for (; head; head = head->next)
        printf("%d%s", head->value, head->next ? " -> " : "\n");
}
