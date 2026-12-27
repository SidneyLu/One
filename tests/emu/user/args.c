// argc/argv from the initial stack (docs/spec/abi.md §5).
// ONETEST-ARGS: alpha beta "gamma delta" ""
#include "rt.h"

int main(int argc, char **argv, char **envp) {
    printf("argc=%d\n", argc);
    for (int i = 1; i < argc; i++)
        printf("argv[%d]=[%s]\n", i, argv[i]);
    printf("argv[argc]==NULL: %s\n", argv[argc] == 0 ? "yes" : "no");
    int n = 0;
    while (envp[n])
        n++;
    printf("envp terminated: yes\n");
    return 0;
}
