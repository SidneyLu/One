#include <signal.h>
#include <stdio.h>

static volatile sig_atomic_t hits;

static void on_usr1(int sig) {
    (void)sig;
    hits++;
}

int main(void) {
    if (signal(SIGUSR1, on_usr1) == SIG_ERR)
        return 1;
    if (raise(SIGUSR1) != 0 || raise(SIGUSR1) != 0)
        return 1;
    printf("hits %d\n", (int)hits);
    return 0;
}
