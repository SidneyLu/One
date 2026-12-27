/* goto and labels: forward and backward jumps, leaving nested loops, cleanup chains,
 * jumping into a block, and labels living in their own name space. */
int putint(int v);
int putnl(void);
int putch(int c);

int find(int m[4][4], int target) {
    int i;
    int j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            if (m[i][j] == target)
                goto found;
    return -1;
found:
    return i * 4 + j;
}

int loop_with_goto(int n) {
    int acc = 0;
    int again = 0;
again:
    if (n <= 0)
        goto done;
    acc += n;
    again++;
    n--;
    goto again;
done:
    return acc * 100 + again;
}

int cleanup(int fail_at) {
    int stage = 0;
    if (fail_at == 1)
        goto fail1;
    stage = 1;
    if (fail_at == 2)
        goto fail2;
    stage = 2;
    if (fail_at == 3)
        goto fail3;
    return 100;
fail3:
    stage += 10;
fail2:
    stage += 100;
fail1:
    stage += 1000;
    return stage;
}

int jump_into(int x) {
    if (x)
        goto inside;
    {
        int y;
        y = 5;
        x = y;
    inside:
        y = 7;
        return y + x;
    }
}

int state_machine(const char *s) {
    int count = 0;
start:
    if (*s == 0)
        goto end;
    if (*s == '(') {
        s++;
        goto in_paren;
    }
    s++;
    goto start;
in_paren:
    if (*s == 0)
        goto end;
    if (*s == ')') {
        count++;
        s++;
        goto start;
    }
    s++;
    goto in_paren;
end:
    return count;
}

int m[4][4];

int main(void) {
    int i;
    int j;
    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            m[i][j] = (i + 1) * (j + 2);
    putint(find(m, 12));
    putch(32);
    putint(find(m, 15));
    putch(32);
    putint(find(m, 2));
    putnl();
    putint(loop_with_goto(10));
    putnl();
    for (i = 0; i < 5; i++) {
        putint(cleanup(i));
        putch(32);
    }
    putnl();
    putint(jump_into(0));
    putch(32);
    putint(jump_into(3));
    putnl();
    putint(state_machine("a(b)c(d)(e"));
    putnl();
    return 0;
}
