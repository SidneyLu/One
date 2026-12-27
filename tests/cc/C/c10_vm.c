/* A small bytecode virtual machine: enums, unions, structures and a function-pointer dispatch table. */
int putint(int v);
int putlong(long v);
int putstr(const char *s);
int putnl(void);
int putch(int c);

enum op { PUSH, LOAD, STORE, ADD, SUB, MUL, LT, JMP, JZ, PRINT, HALT, NUM_OPS };

struct insn {
    enum op op;
    long arg;
};

struct vm {
    long stack[64];
    int sp;
    long vars[8];
    int pc;
    int running;
    long steps;
};

typedef void (*handler)(struct vm *, long);

void op_push(struct vm *m, long a) {
    m->stack[m->sp++] = a;
}
void op_load(struct vm *m, long a) {
    m->stack[m->sp++] = m->vars[a];
}
void op_store(struct vm *m, long a) {
    m->vars[a] = m->stack[--m->sp];
}
void op_add(struct vm *m, long a) {
    m->sp--;
    m->stack[m->sp - 1] += m->stack[m->sp];
}
void op_sub(struct vm *m, long a) {
    m->sp--;
    m->stack[m->sp - 1] -= m->stack[m->sp];
}
void op_mul(struct vm *m, long a) {
    m->sp--;
    m->stack[m->sp - 1] *= m->stack[m->sp];
}
void op_lt(struct vm *m, long a) {
    m->sp--;
    m->stack[m->sp - 1] = m->stack[m->sp - 1] < m->stack[m->sp];
}
void op_jmp(struct vm *m, long a) {
    m->pc = (int)a;
}
void op_jz(struct vm *m, long a) {
    if (m->stack[--m->sp] == 0)
        m->pc = (int)a;
}
void op_print(struct vm *m, long a) {
    putlong(m->stack[--m->sp]);
    putch(32);
}
void op_halt(struct vm *m, long a) {
    m->running = 0;
}

handler table[NUM_OPS] = {
    [PUSH] = op_push, [LOAD] = op_load, [STORE] = op_store, [ADD] = op_add,
    [SUB] = op_sub,   [MUL] = op_mul,   [LT] = op_lt,       [JMP] = op_jmp,
    [JZ] = op_jz,     [PRINT] = op_print, [HALT] = op_halt,
};

/* vars[0] = n, vars[1] = acc, vars[2] = i ; acc = n! printing each partial product */
struct insn factorial[] = {
    {PUSH, 1}, {STORE, 1}, {PUSH, 1}, {STORE, 2},
    /* 4: loop while i < n + 1 */
    {LOAD, 2}, {LOAD, 0}, {PUSH, 1}, {ADD, 0}, {LT, 0}, {JZ, 21},
    {LOAD, 1}, {LOAD, 2}, {MUL, 0}, {STORE, 1},
    {LOAD, 1}, {PRINT, 0},
    {LOAD, 2}, {PUSH, 1}, {ADD, 0}, {STORE, 2},
    {JMP, 4},
    /* 21 */
    {LOAD, 1}, {PRINT, 0}, {HALT, 0},
};

/* fibonacci: vars[0] = count, vars[1] = a, vars[2] = b, vars[3] = t */
struct insn fib[] = {
    {PUSH, 0}, {STORE, 1}, {PUSH, 1}, {STORE, 2},
    /* 4 */
    {PUSH, 0}, {LOAD, 0}, {LT, 0}, {JZ, 22},
    {LOAD, 1}, {LOAD, 2}, {ADD, 0}, {STORE, 3},
    {LOAD, 2}, {STORE, 1}, {LOAD, 3}, {STORE, 2},
    {LOAD, 0}, {PUSH, 1}, {SUB, 0}, {STORE, 0},
    {JMP, 4}, {HALT, 0},
    /* 22 */
    {LOAD, 1}, {PRINT, 0}, {HALT, 0},
};

long run(const struct insn *prog, long n) {
    struct vm m;
    m.sp = 0;
    m.pc = 0;
    m.running = 1;
    m.steps = 0;
    m.vars[0] = n;
    while (m.running) {
        const struct insn *i = &prog[m.pc++];
        table[i->op](&m, i->arg);
        m.steps++;
    }
    return m.steps;
}

int main(void) {
    long steps;
    steps = run(factorial, 10);
    putnl();
    putlong(steps);
    putnl();
    steps = run(fib, 50);
    putnl();
    putlong(steps);
    putnl();
    return 0;
}
