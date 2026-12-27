#ifndef COUNTER_H
#define COUNTER_H

void counter_add(int n);
int counter_get(void);
int names_total(void);

extern const char *const counter_names[];
extern const int counter_name_count;

/* implemented in assembly (mul_add.s) */
long asm_mul_add(long a, long b, long c);
long asm_call_back(long (*fn)(long), long arg);

#endif
