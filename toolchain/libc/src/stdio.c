#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern long __syscall6(long nr, long a0, long a1, long a2, long a3, long a4, long a5);

struct _one_file {
    int fd;
    int eof;
    int err;
    int unbuf;
    int linebuf;
    int own;
    int buf_init;
    unsigned char wbuf[BUFSIZ];
    size_t wlen;
};

static FILE _stdin_f  = {0, 0, 0, 1, 0, 0, 1, {0}, 0};
static FILE _stdout_f = {1, 0, 0, 0, 0, 0, 0, {0}, 0};
static FILE _stderr_f = {2, 0, 0, 1, 0, 0, 1, {0}, 0};

FILE *stdin  = &_stdin_f;
FILE *stdout = &_stdout_f;
FILE *stderr = &_stderr_f;

int fileno(FILE *fp) { return fp ? fp->fd : -1; }
int feof(FILE *fp) { return fp ? fp->eof : 0; }
int ferror(FILE *fp) { return fp ? fp->err : 0; }
void clearerr(FILE *fp) { if (fp) { fp->eof = 0; fp->err = 0; } }

int fflush(FILE *fp) {
    if (!fp) return fflush(stdout) | fflush(stderr);
    if (fp->wlen > 0) {
        ssize_t n = write(fp->fd, fp->wbuf, fp->wlen);
        fp->wlen = 0;
        if (n < 0) { fp->err = 1; return EOF; }
    }
    return 0;
}

FILE *fdopen(int fd, const char *mode) {
    (void)mode;
    if (fd < 0) return NULL;
    FILE *fp = (FILE *)calloc(1, sizeof(FILE));
    if (!fp) return NULL;
    fp->fd = fd;
    fp->own = 1;
    return fp;
}

FILE *fopen(const char *path, const char *mode) {
    int flags = 0;
    if (mode[0] == 'r') flags = strchr(mode, '+') ? O_RDWR : O_RDONLY;
    else if (mode[0] == 'w') flags = (strchr(mode, '+') ? O_RDWR : O_WRONLY) | O_CREAT | O_TRUNC;
    else if (mode[0] == 'a') flags = (strchr(mode, '+') ? O_RDWR : O_WRONLY) | O_CREAT | O_APPEND;
    else return NULL;
    int fd = open(path, flags, 0644);
    if (fd < 0) return NULL;
    return fdopen(fd, mode);
}

int fclose(FILE *fp) {
    if (!fp) return EOF;
    fflush(fp);
    int r = close(fp->fd);
    if (fp->own) free(fp);
    return r;
}

size_t fwrite(const void *ptr, size_t size, size_t nmemb, FILE *fp) {
    size_t total = size * nmemb;
    if (!fp || total == 0) return 0;
    if (!fp->buf_init) {
        fp->buf_init = 1;
        fp->linebuf = isatty(fp->fd);
    }
    const unsigned char *s = (const unsigned char *)ptr;
    if (fp->unbuf) {
        ssize_t n = write(fp->fd, s, total);
        if (n < 0) { fp->err = 1; return 0; }
        return (size_t)n / (size ? size : 1);
    }
    for (size_t i = 0; i < total; i++) {
        fp->wbuf[fp->wlen++] = s[i];
        if (fp->wlen == BUFSIZ || (fp->linebuf && s[i] == '\n')) {
            if (fflush(fp) == EOF) return i / (size ? size : 1);
        }
    }
    return nmemb;
}

size_t fread(void *ptr, size_t size, size_t nmemb, FILE *fp) {
    size_t total = size * nmemb;
    if (!fp || total == 0) return 0;
    fflush(fp);
    ssize_t n = read(fp->fd, ptr, total);
    if (n == 0) { fp->eof = 1; return 0; }
    if (n < 0) { fp->err = 1; return 0; }
    return (size_t)n / (size ? size : 1);
}

int fputc(int c, FILE *fp) {
    unsigned char ch = (unsigned char)c;
    return fwrite(&ch, 1, 1, fp) == 1 ? (int)ch : EOF;
}
int putc(int c, FILE *fp) { return fputc(c, fp); }
int putchar(int c) { return fputc(c, stdout); }

int fgetc(FILE *fp) {
    unsigned char ch;
    return fread(&ch, 1, 1, fp) == 1 ? (int)ch : EOF;
}
int getc(FILE *fp) { return fgetc(fp); }
int getchar(void) { return fgetc(stdin); }

int fputs(const char *s, FILE *fp) {
    size_t n = strlen(s);
    return fwrite(s, 1, n, fp) == n ? 0 : EOF;
}
int puts(const char *s) {
    if (fputs(s, stdout) == EOF) return EOF;
    return fputc('\n', stdout);
}

char *fgets(char *s, int size, FILE *fp) {
    if (size <= 0) return NULL;
    int i = 0;
    while (i + 1 < size) {
        int c = fgetc(fp);
        if (c == EOF) {
            if (i == 0) return NULL;
            break;
        }
        s[i++] = (char)c;
        if (c == '\n') break;
    }
    s[i] = '\0';
    return s;
}

int fseek(FILE *fp, long offset, int whence) {
    fflush(fp);
    fp->eof = 0;
    off_t r = lseek(fp->fd, offset, whence);
    return r < 0 ? -1 : 0;
}

long ftell(FILE *fp) {
    fflush(fp);
    return (long)lseek(fp->fd, 0, SEEK_CUR);
}

void rewind(FILE *fp) {
    fseek(fp, 0, SEEK_SET);
    clearerr(fp);
}

int remove(const char *path) {
    long r = __syscall6(35, AT_FDCWD, (long)path, 0, 0, 0, 0);
    if (r == -21) r = __syscall6(35, AT_FDCWD, (long)path, AT_REMOVEDIR, 0, 0, 0);
    if (r < 0) { errno = (int)-r; return -1; }
    return 0;
}

int rename(const char *oldpath, const char *newpath) {
    long r = __syscall6(38, AT_FDCWD, (long)oldpath, AT_FDCWD, (long)newpath, 0, 0);
    if (r < 0) { errno = (int)-r; return -1; }
    return 0;
}

void perror(const char *s) {
    if (s && *s) fprintf(stderr, "%s: ", s);
    fprintf(stderr, "error %d\n", errno);
}

/* ---------------- printf family ---------------- */

typedef struct {
    char *buf;
    size_t cap;
    size_t len;
} fmt_out_t;

static void fout_ch(fmt_out_t *o, char c) {
    if (o->buf && o->len + 1 < o->cap) o->buf[o->len] = c;
    o->len++;
}

static void fout_str(fmt_out_t *o, const char *s, size_t n) {
    for (size_t i = 0; i < n; i++) fout_ch(o, s[i]);
}

static void fout_pad(fmt_out_t *o, char c, int count) {
    for (int i = 0; i < count; i++) fout_ch(o, c);
}

int vsnprintf(char *buf, size_t size, const char *fmt, va_list ap) {
    fmt_out_t o = {buf, size, 0};
    for (const char *p = fmt; *p; p++) {
        if (*p != '%') { fout_ch(&o, *p); continue; }
        p++;
        int f_left = 0, f_plus = 0, f_space = 0, f_zero = 0, f_alt = 0;
        for (;; p++) {
            if (*p == '-') f_left = 1;
            else if (*p == '+') f_plus = 1;
            else if (*p == ' ') f_space = 1;
            else if (*p == '0') f_zero = 1;
            else if (*p == '#') f_alt = 1;
            else break;
        }
        int width = 0;
        if (*p == '*') { width = va_arg(ap, int); p++; if (width < 0) { f_left = 1; width = -width; } }
        else while (isdigit((unsigned char)*p)) width = width * 10 + (*p++ - '0');

        int prec = -1;
        if (*p == '.') {
            p++;
            prec = 0;
            if (*p == '*') { prec = va_arg(ap, int); p++; }
            else while (isdigit((unsigned char)*p)) prec = prec * 10 + (*p++ - '0');
        }

        int len_mod = 0; /* -2=hh, -1=h, 0=int, 1=l, 2=ll */
        if (*p == 'h') { p++; if (*p == 'h') { len_mod = -2; p++; } else len_mod = -1; }
        else if (*p == 'l') { p++; if (*p == 'l') { len_mod = 2; p++; } else len_mod = 1; }
        else if (*p == 'z' || *p == 't') { p++; len_mod = 1; }

        char spec = *p;
        if (spec == '%') { fout_ch(&o, '%'); continue; }
        if (spec == 'c') {
            char ch = (char)va_arg(ap, int);
            if (!f_left && width > 1) fout_pad(&o, ' ', width - 1);
            fout_ch(&o, ch);
            if (f_left && width > 1) fout_pad(&o, ' ', width - 1);
            continue;
        }
        if (spec == 's') {
            const char *s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            size_t sl = strlen(s);
            if (prec >= 0 && (size_t)prec < sl) sl = (size_t)prec;
            int pad = (width > (int)sl) ? (width - (int)sl) : 0;
            if (!f_left) fout_pad(&o, ' ', pad);
            fout_str(&o, s, sl);
            if (f_left) fout_pad(&o, ' ', pad);
            continue;
        }

        int is_signed = (spec == 'd' || spec == 'i');
        int base = (spec == 'x' || spec == 'X' || spec == 'p') ? 16 : (spec == 'o') ? 8 : 10;
        const char *digits = (spec == 'X') ? "0123456789ABCDEF" : "0123456789abcdef";
        unsigned long long uv = 0;
        char prefix[4]; int plen = 0;

        if (spec == 'p') {
            uv = (unsigned long long)(uintptr_t)va_arg(ap, void *);
            prefix[plen++] = '0'; prefix[plen++] = 'x';
        } else if (is_signed) {
            long long sv = 0;
            if (len_mod == 2 || len_mod == 1) sv = va_arg(ap, long long);
            else if (len_mod == -1) sv = (short)va_arg(ap, int);
            else if (len_mod == -2) sv = (signed char)va_arg(ap, int);
            else sv = va_arg(ap, int);
            if (sv < 0) { prefix[plen++] = '-'; uv = (unsigned long long)(0ULL - (unsigned long long)sv); }
            else {
                uv = (unsigned long long)sv;
                if (f_plus) prefix[plen++] = '+';
                else if (f_space) prefix[plen++] = ' ';
            }
        } else {
            if (len_mod == 2 || len_mod == 1) uv = va_arg(ap, unsigned long long);
            else if (len_mod == -1) uv = (unsigned short)va_arg(ap, unsigned int);
            else if (len_mod == -2) uv = (unsigned char)va_arg(ap, unsigned int);
            else uv = va_arg(ap, unsigned int);
            if (f_alt && uv != 0) {
                if (spec == 'o') prefix[plen++] = '0';
                else if (spec == 'x') { prefix[plen++] = '0'; prefix[plen++] = 'x'; }
                else if (spec == 'X') { prefix[plen++] = '0'; prefix[plen++] = 'X'; }
            }
        }

        char dbuf[64]; int dlen = 0;
        if (uv == 0) {
            if (prec != 0) dbuf[dlen++] = '0';
        } else {
            while (uv > 0) { dbuf[dlen++] = digits[uv % (unsigned)base]; uv /= (unsigned)base; }
        }
        int zpad = (prec > dlen) ? (prec - dlen) : 0;
        int total = plen + zpad + dlen;
        int pad = (width > total) ? (width - total) : 0;
        if (!f_left && (!f_zero || prec >= 0)) fout_pad(&o, ' ', pad);
        fout_str(&o, prefix, (size_t)plen);
        if (!f_left && f_zero && prec < 0) fout_pad(&o, '0', pad);
        fout_pad(&o, '0', zpad);
        for (int i = dlen - 1; i >= 0; i--) fout_ch(&o, dbuf[i]);
        if (f_left) fout_pad(&o, ' ', pad);
    }
    if (buf && size > 0) {
        size_t nul = o.len < size ? o.len : size - 1;
        buf[nul] = '\0';
    }
    return (int)o.len;
}

int snprintf(char *buf, size_t size, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    int r = vsnprintf(buf, size, fmt, ap);
    va_end(ap); return r;
}
int vsprintf(char *buf, const char *fmt, va_list ap) { return vsnprintf(buf, (size_t)-1 >> 1, fmt, ap); }
int sprintf(char *buf, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    int r = vsprintf(buf, fmt, ap);
    va_end(ap); return r;
}
int vfprintf(FILE *fp, const char *fmt, va_list ap) {
    va_list ap2; va_copy(ap2, ap);
    char stack_buf[512];
    int n = vsnprintf(stack_buf, sizeof(stack_buf), fmt, ap);
    if (n < (int)sizeof(stack_buf)) {
        fwrite(stack_buf, 1, (size_t)n, fp);
        va_end(ap2);
        return n;
    }
    char *heap_buf = (char *)malloc((size_t)n + 1);
    if (!heap_buf) { va_end(ap2); return -1; }
    vsnprintf(heap_buf, (size_t)n + 1, fmt, ap2);
    fwrite(heap_buf, 1, (size_t)n, fp);
    free(heap_buf);
    va_end(ap2);
    return n;
}
int fprintf(FILE *fp, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    int r = vfprintf(fp, fmt, ap);
    va_end(ap); return r;
}
int vprintf(const char *fmt, va_list ap) { return vfprintf(stdout, fmt, ap); }
int printf(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    int r = vfprintf(stdout, fmt, ap);
    va_end(ap); return r;
}
int vdprintf(int fd, const char *fmt, va_list ap) {
    char buf[1024];
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    return (int)write(fd, buf, (size_t)(n < 1024 ? n : 1023));
}
int dprintf(int fd, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    int r = vdprintf(fd, fmt, ap);
    va_end(ap); return r;
}

int sscanf(const char *str, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    int assigned = 0;
    const char *s = str, *f = fmt;
    while (*f && *s) {
        if (isspace((unsigned char)*f)) {
            while (isspace((unsigned char)*f)) f++;
            while (isspace((unsigned char)*s)) s++;
            continue;
        }
        if (*f != '%') {
            if (*f != *s) break;
            f++; s++; continue;
        }
        f++;
        if (*f == 'd') {
            char *end = NULL;
            *va_arg(ap, int *) = (int)strtol(s, &end, 10);
            if (end == s) break;
            s = end; assigned++;
        } else if (*f == 'u') {
            char *end = NULL;
            *va_arg(ap, unsigned int *) = (unsigned int)strtoul(s, &end, 10);
            if (end == s) break;
            s = end; assigned++;
        } else if (*f == 'x') {
            char *end = NULL;
            *va_arg(ap, unsigned int *) = (unsigned int)strtoul(s, &end, 16);
            if (end == s) break;
            s = end; assigned++;
        } else if (*f == 's') {
            while (isspace((unsigned char)*s)) s++;
            char *dst = va_arg(ap, char *);
            while (*s && !isspace((unsigned char)*s)) *dst++ = *s++;
            *dst = '\0'; assigned++;
        } else if (*f == 'c') {
            *va_arg(ap, char *) = *s++; assigned++;
        }
        f++;
    }
    va_end(ap);
    return assigned;
}
