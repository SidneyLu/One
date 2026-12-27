#ifndef LIST_H
#define LIST_H

struct item {
    int value;
    struct item *next;
};

typedef int (*reducer)(int, int);

struct item *list_push(struct item *head, int value);
int list_count(const struct item *head);
int list_reduce(const struct item *head, reducer f, int init);
void list_print(const struct item *head);

extern int list_allocations;
extern const char list_name[];
extern int primes[];

static inline int list_is_empty(const struct item *head) {
    return head == 0;
}

#endif
