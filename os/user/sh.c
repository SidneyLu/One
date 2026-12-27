/* os-08: minimal OneOS /bin/sh implementing contract §2:
 * - prompt "$ "
 * - `;`-separated commands
 * - builtins: cd, echo, poweroff
 * - `$?` expansion
 * - trailing `&` background flag
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/reboot.h>
#ifndef LINUX_REBOOT_CMD_POWER_OFF
#define LINUX_REBOOT_CMD_POWER_OFF 0x4321fedc
#endif

static int last_rc = 0;

static void print_expanded(const char *s) {
    while (*s) {
        if (s[0] == '$' && s[1] == '?') {
            printf("%d", last_rc);
            s += 2;
        } else {
            putchar(*s++);
        }
    }
}

static void run_cmd(char *cmd) {
    while (*cmd == ' ' || *cmd == '\t') cmd++;
    size_t len = strlen(cmd);
    while (len > 0 && (cmd[len - 1] == ' ' || cmd[len - 1] == '\t' || cmd[len - 1] == '\r' || cmd[len - 1] == '\n')) {
        cmd[--len] = '\0';
    }
    if (len == 0) return;

    int bg = 0;
    if (cmd[len - 1] == '&') {
        bg = 1;
        cmd[--len] = '\0';
        while (len > 0 && (cmd[len - 1] == ' ' || cmd[len - 1] == '\t')) cmd[--len] = '\0';
    }
    (void)bg;

    if (strncmp(cmd, "echo", 4) == 0 && (cmd[4] == '\0' || cmd[4] == ' ')) {
        const char *arg = (cmd[4] == ' ') ? cmd + 5 : "";
        size_t alen = strlen(arg);
        if (alen >= 2 && arg[0] == '"' && arg[alen - 1] == '"') {
            char tmp[256];
            size_t n = alen - 2;
            if (n > 255) n = 255;
            memcpy(tmp, arg + 1, n);
            tmp[n] = '\0';
            print_expanded(tmp);
        } else {
            print_expanded(arg);
        }
        putchar('\n');
        last_rc = 0;
        return;
    }

    if (strncmp(cmd, "cd", 2) == 0 && (cmd[2] == '\0' || cmd[2] == ' ')) {
        const char *dir = (cmd[2] == ' ') ? cmd + 3 : "/";
        while (*dir == ' ') dir++;
        last_rc = (chdir(dir) == 0) ? 0 : 1;
        return;
    }

    if (strcmp(cmd, "poweroff") == 0) {
        (void)reboot(LINUX_REBOOT_CMD_POWER_OFF);
        exit(0);
    }

    fprintf(stderr, "sh: unknown command: %s\n", cmd);
    last_rc = 127;
}

int main(void) {
    char line[512];
    for (;;) {
        fputs("$ ", stdout);
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin)) break;
        char *p = line;
        while (*p) {
            char *semi = strchr(p, ';');
            if (semi) *semi = '\0';
            run_cmd(p);
            if (!semi) break;
            p = semi + 1;
        }
    }
    return last_rc;
}
