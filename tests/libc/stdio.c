#include <stdio.h>
#include <string.h>

int main(void) {
    FILE *f = fopen("data.txt", "w");
    printf("fopen-w=%d\n", f != NULL);
    fputs("first line\n", f);
    fprintf(f, "number %d\n", 77);
    fputc('X', f);
    fputc('\n', f);
    printf("fwrite=%zu\n", fwrite("abcdef", 1, 6, f));
    printf("fclose=%d\n", fclose(f));

    f = fopen("data.txt", "r");
    char line[64];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\n")] = 0;
        printf("line=[%s]\n", line);
    }
    printf("feof=%d ferror=%d\n", feof(f) != 0, ferror(f) != 0);
    rewind(f);
    printf("fgetc=%c%c\n", fgetc(f), getc(f));
    fseek(f, -6, SEEK_END);
    char tail[8] = {0};
    printf("fread=%zu [%s] ftell=%ld\n", fread(tail, 1, 6, f), tail, ftell(f));
    printf("fgetc-eof=%d\n", fgetc(f) == EOF);
    fclose(f);

    f = fopen("data.txt", "a");
    fputs("appended\n", f);
    fclose(f);
    f = fopen("data.txt", "r");
    int lines = 0, c;
    while ((c = fgetc(f)) != EOF)
        lines += c == '\n';
    fclose(f);
    printf("lines-after-append=%d\n", lines);
    printf("rename=%d\n", rename("data.txt", "renamed.txt"));
    printf("fopen-old=%d\n", fopen("data.txt", "r") == NULL);
    printf("remove=%d\n", remove("renamed.txt"));
    printf("fopen-missing=%d\n", fopen("renamed.txt", "r") == NULL);
    printf("fileno=%d %d %d\n", fileno(stdin), fileno(stdout), fileno(stderr));
    fflush(stdout);
    return 0;
}
