#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static void show(const char *label, const char *s) { printf("%s=[%s]\n", label, s ? s : "NULL"); }

int main(void) {
    char buf[64];
    memset(buf, 'x', sizeof buf);
    memcpy(buf, "hello world", 12);
    show("memcpy", buf);
    memmove(buf + 2, buf, 11);
    show("memmove-overlap-right", buf);
    memmove(buf, buf + 2, 11);
    show("memmove-overlap-left", buf);
    printf("memcmp=%d %d %d\n", memcmp("abc", "abd", 3) < 0, memcmp("abc", "abc", 3), memcmp("\xff", "\x01", 1) > 0);
    printf("memchr=%ld\n", (long)((char *)memchr(buf, 'w', 11) - buf));
    printf("strlen=%zu strnlen=%zu\n", strlen("twelve chars"), strnlen("twelve chars", 5));
    strcpy(buf, "abc");
    strcat(buf, "def");
    strncat(buf, "ghijkl", 3);
    show("strcat", buf);
    char pad[8];
    memset(pad, '#', sizeof pad);
    strncpy(pad, "ab", 6);
    printf("strncpy=%d %d %d %c\n", pad[0], pad[2], pad[5], pad[6]);
    printf("strcmp=%d %d %d\n", strcmp("a", "b") < 0, strcmp("b", "a") > 0, strcmp("same", "same"));
    printf("strncmp=%d %d\n", strncmp("abcX", "abcY", 3), strncmp("abcX", "abcY", 4) < 0);
    show("strchr", strchr("path/to/file", '/'));
    show("strrchr", strrchr("path/to/file", '/'));
    show("strchr-nul", strchr("abc", '\0') ? "found-terminator" : "no");
    show("strstr", strstr("the haystack has a needle in it", "needle"));
    show("strstr-miss", strstr("abc", "abd"));
    show("strstr-empty", strstr("abc", ""));
    printf("strspn=%zu strcspn=%zu\n", strspn("aaabbbccc", "ab"), strcspn("hello, world", ",;"));
    show("strpbrk", strpbrk("key=value;x", "=;"));
    char *d = strdup("duplicate");
    char *nd = strndup("truncate me", 8);
    show("strdup", d);
    show("strndup", nd);
    free(d);
    free(nd);
    char line[] = "  alpha, beta ,,gamma  ";
    char *save, *tok;
    for (tok = strtok_r(line, " ,", &save); tok; tok = strtok_r(NULL, " ,", &save))
        show("token", tok);
    printf("strcasecmp=%d %d strncasecmp=%d\n", strcasecmp("HeLLo", "hello"), strcasecmp("a", "B") < 0,
           strncasecmp("ABCdef", "abcxyz", 3));
    return 0;
}
