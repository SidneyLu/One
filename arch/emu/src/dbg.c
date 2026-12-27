#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "emu_internal.h"

#define SHT_SYMTAB 2u
#define STT_FUNC   2u
#define MAX_BP     32
#define MAX_WP     16

typedef struct {
    uint64_t addr;
    uint64_t size;
    char *name;
} emu_sym_t;

typedef struct {
    uint64_t addr;
    uint64_t last_val;
    int valid;
} emu_wp_t;

typedef struct {
    emu_sym_t *syms;
    size_t sym_count;
    int ftrace_depth;
    uint64_t bps[MAX_BP];
    size_t bp_count;
    emu_wp_t wps[MAX_WP];
    size_t wp_count;
} emu_dbg_t;

static uint16_t rd16le(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd32le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t rd64le(const uint8_t *p) {
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) {
        v |= (uint64_t)p[i] << (i * 8);
    }
    return v;
}

static emu_dbg_t *ensure_dbg(one_emu_t *e) {
    if (!e->dbg) {
        e->dbg = calloc(1, sizeof(emu_dbg_t));
    }
    return (emu_dbg_t *)e->dbg;
}

void emu_dbg_free(one_emu_t *e) {
    if (!e || !e->dbg) {
        return;
    }
    emu_dbg_t *d = (emu_dbg_t *)e->dbg;
    for (size_t i = 0; i < d->sym_count; i++) {
        free(d->syms[i].name);
    }
    free(d->syms);
    free(d);
    e->dbg = NULL;
}

int emu_dbg_load_syms(one_emu_t *e, const char *elf_path) {
    emu_dbg_t *d = ensure_dbg(e);
    if (!d) {
        return -1;
    }
    FILE *fp = fopen(elf_path, "rb");
    if (!fp) {
        return -1;
    }
    fseek(fp, 0, SEEK_END);
    long fsize = ftell(fp);
    if (fsize < 64) {
        fclose(fp);
        return -1;
    }
    fseek(fp, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc((size_t)fsize);
    if (!buf || fread(buf, 1, (size_t)fsize, fp) != (size_t)fsize) {
        free(buf);
        fclose(fp);
        return -1;
    }
    fclose(fp);

    uint64_t shoff = rd64le(buf + 40);
    uint16_t shentsize = rd16le(buf + 58);
    uint16_t shnum = rd16le(buf + 60);
    if (shentsize < 64 || shoff + (uint64_t)shnum * shentsize > (uint64_t)fsize) {
        free(buf);
        return -1;
    }

    for (uint16_t i = 0; i < shnum; i++) {
        const uint8_t *sh = buf + shoff + (uint64_t)i * shentsize;
        uint32_t sh_type = rd32le(sh + 4);
        if (sh_type != SHT_SYMTAB) {
            continue;
        }
        uint64_t sym_off = rd64le(sh + 24);
        uint64_t sym_sz = rd64le(sh + 32);
        uint32_t str_idx = rd32le(sh + 40);
        uint64_t sym_ent = rd64le(sh + 56);
        if (sym_ent < 24 || str_idx >= shnum) {
            continue;
        }
        const uint8_t *str_sh = buf + shoff + (uint64_t)str_idx * shentsize;
        uint64_t str_off = rd64le(str_sh + 24);
        uint64_t str_sz = rd64le(str_sh + 32);
        if (sym_off + sym_sz > (uint64_t)fsize || str_off + str_sz > (uint64_t)fsize) {
            continue;
        }
        size_t n = (size_t)(sym_sz / sym_ent);
        for (size_t j = 0; j < n; j++) {
            const uint8_t *sym = buf + sym_off + j * sym_ent;
            uint32_t st_name = rd32le(sym + 0);
            uint8_t st_info = sym[4];
            uint64_t st_val = rd64le(sym + 8);
            uint64_t st_sz = rd64le(sym + 16);
            if ((st_info & 0xFu) != STT_FUNC && st_sz == 0) {
                continue;
            }
            if (st_name >= str_sz || st_val == 0) {
                continue;
            }
            const char *name = (const char *)(buf + str_off + st_name);
            if (!*name) {
                continue;
            }
            emu_sym_t *ns = (emu_sym_t *)realloc(d->syms, (d->sym_count + 1) * sizeof(*ns));
            if (!ns) {
                break;
            }
            d->syms = ns;
            size_t len = strlen(name);
            char *copy = (char *)malloc(len + 1);
            if (!copy) {
                break;
            }
            memcpy(copy, name, len + 1);
            d->syms[d->sym_count].addr = st_val;
            d->syms[d->sym_count].size = st_sz;
            d->syms[d->sym_count].name = copy;
            d->sym_count++;
        }
    }

    free(buf);
    return 0;
}

static const char *lookup_sym(const emu_dbg_t *d, uint64_t addr, uint64_t *off_out) {
    if (!d) {
        return NULL;
    }
    const char *best = NULL;
    uint64_t best_addr = 0;
    for (size_t i = 0; i < d->sym_count; i++) {
        uint64_t a = d->syms[i].addr;
        uint64_t s = d->syms[i].size;
        if (addr >= a && (s == 0 || addr < a + s)) {
            if (!best || a > best_addr) {
                best = d->syms[i].name;
                best_addr = a;
            }
        }
    }
    if (best && off_out) {
        *off_out = addr - best_addr;
    }
    return best;
}

void emu_dbg_ftrace_call(one_emu_t *e, uint64_t pc, uint64_t target) {
    emu_dbg_t *d = (emu_dbg_t *)e->dbg;
    int depth = d ? d->ftrace_depth : 0;
    uint64_t off = 0;
    const char *name = lookup_sym(d, target, &off);
    fprintf(stderr, "ftrace: 0x%016llx: ", (unsigned long long)pc);
    for (int i = 0; i < depth; i++) {
        fputc(' ', stderr);
    }
    if (name) {
        fprintf(stderr, "call [%s@0x%llx]\n", name, (unsigned long long)target);
    } else {
        fprintf(stderr, "call [???@0x%llx]\n", (unsigned long long)target);
    }
    if (d) {
        d->ftrace_depth++;
    }
}

void emu_dbg_ftrace_ret(one_emu_t *e, uint64_t pc, uint64_t target) {
    emu_dbg_t *d = (emu_dbg_t *)e->dbg;
    if (d && d->ftrace_depth > 0) {
        d->ftrace_depth--;
    }
    int depth = d ? d->ftrace_depth : 0;
    uint64_t off = 0;
    const char *name = lookup_sym(d, pc, &off);
    fprintf(stderr, "ftrace: 0x%016llx: ", (unsigned long long)pc);
    for (int i = 0; i < depth; i++) {
        fputc(' ', stderr);
    }
    if (name) {
        fprintf(stderr, "ret  [%s -> 0x%llx]\n", name, (unsigned long long)target);
    } else {
        fprintf(stderr, "ret  [??? -> 0x%llx]\n", (unsigned long long)target);
    }
}

static void print_regs(const one_emu_t *e) {
    a64_state_t st;
    one_emu_get_state((one_emu_t *)e, &st);
    uint64_t sp = (st.pstate & 1u) ? st.sp_el1 : st.sp_el0;
    printf("pc     = 0x%016llx  pstate = 0x%08x  nzcv = %x  sp = 0x%016llx\n",
           (unsigned long long)st.pc, st.pstate, (st.pstate >> 28) & 0xFu, (unsigned long long)sp);
    for (int i = 0; i < 31; i++) {
        printf("x%-2d    = 0x%016llx%s", i, (unsigned long long)st.x[i], (i % 2 == 1 || i == 30) ? "\n" : "  ");
    }
}

static int check_bp(const emu_dbg_t *d, uint64_t pc) {
    for (size_t i = 0; i < d->bp_count; i++) {
        if (d->bps[i] == pc) {
            return 1;
        }
    }
    return 0;
}

static int check_wp(one_emu_t *e, emu_dbg_t *d) {
    for (size_t i = 0; i < d->wp_count; i++) {
        uint64_t val = 0;
        if (emu_mem_read64(e, d->wps[i].addr, &val) == ONE_EMU_OK) {
            if (d->wps[i].valid && val != d->wps[i].last_val) {
                printf("watchpoint hit at 0x%016llx: 0x%016llx -> 0x%016llx\n",
                       (unsigned long long)d->wps[i].addr,
                       (unsigned long long)d->wps[i].last_val,
                       (unsigned long long)val);
                d->wps[i].last_val = val;
                return 1;
            }
            d->wps[i].last_val = val;
            d->wps[i].valid = 1;
        }
    }
    return 0;
}

int emu_dbg_repl(one_emu_t *e) {
    emu_dbg_t *d = ensure_dbg(e);
    if (!d) {
        return 1;
    }
    char line[256];
    for (;;) {
        fputs("(emu) ", stdout);
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin)) {
            return 0;
        }
        char *cmd = strtok(line, " \t\r\n");
        if (!cmd) {
            continue;
        }
        if (strcmp(cmd, "q") == 0 || strcmp(cmd, "quit") == 0) {
            return 0;
        } else if (strcmp(cmd, "si") == 0) {
            char *arg = strtok(NULL, " \t\r\n");
            uint64_t n = arg ? strtoull(arg, NULL, 0) : 1;
            for (uint64_t i = 0; i < n; i++) {
                int rc = one_emu_step(e, 1);
                if (rc == ONE_EMU_HALTED) {
                    printf("halted with exit code %d\n", one_emu_exit_code(e));
                    return one_emu_exit_code(e);
                }
                if (rc != ONE_EMU_OK) {
                    return 1;
                }
                if (check_wp(e, d)) {
                    break;
                }
            }
            printf("pc = 0x%016llx\n", (unsigned long long)e->st.pc);
        } else if (strcmp(cmd, "c") == 0) {
            for (;;) {
                int rc = one_emu_step(e, 1);
                if (rc == ONE_EMU_HALTED) {
                    printf("halted with exit code %d\n", one_emu_exit_code(e));
                    return one_emu_exit_code(e);
                }
                if (rc != ONE_EMU_OK) {
                    return 1;
                }
                if (check_bp(d, e->st.pc)) {
                    printf("breakpoint hit at 0x%016llx\n", (unsigned long long)e->st.pc);
                    break;
                }
                if (check_wp(e, d)) {
                    break;
                }
            }
        } else if (strcmp(cmd, "info") == 0) {
            char *what = strtok(NULL, " \t\r\n");
            if (what && strcmp(what, "r") == 0) {
                print_regs(e);
            } else {
                puts("usage: info r");
            }
        } else if (strcmp(cmd, "x") == 0) {
            char *a_s = strtok(NULL, " \t\r\n");
            char *n_s = strtok(NULL, " \t\r\n");
            if (!a_s) {
                puts("usage: x ADDR [N]");
                continue;
            }
            uint64_t addr = strtoull(a_s, NULL, 0);
            uint64_t count = n_s ? strtoull(n_s, NULL, 0) : 1;
            for (uint64_t i = 0; i < count; i++) {
                uint64_t val = 0;
                if (emu_mem_read64(e, addr + i * 8, &val) != ONE_EMU_OK) {
                    break;
                }
                printf("0x%016llx: 0x%016llx\n", (unsigned long long)(addr + i * 8), (unsigned long long)val);
            }
        } else if (strcmp(cmd, "b") == 0) {
            char *a_s = strtok(NULL, " \t\r\n");
            if (!a_s || d->bp_count >= MAX_BP) {
                puts("usage: b ADDR");
                continue;
            }
            uint64_t addr = strtoull(a_s, NULL, 0);
            d->bps[d->bp_count++] = addr;
            printf("breakpoint set at 0x%016llx\n", (unsigned long long)addr);
        } else if (strcmp(cmd, "w") == 0) {
            char *a_s = strtok(NULL, " \t\r\n");
            if (!a_s || d->wp_count >= MAX_WP) {
                puts("usage: w ADDR");
                continue;
            }
            uint64_t addr = strtoull(a_s, NULL, 0);
            uint64_t val = 0;
            int valid = (emu_mem_read64(e, addr, &val) == ONE_EMU_OK);
            d->wps[d->wp_count].addr = addr;
            d->wps[d->wp_count].last_val = val;
            d->wps[d->wp_count].valid = valid;
            d->wp_count++;
            printf("watchpoint set at 0x%016llx\n", (unsigned long long)addr);
        } else {
            puts("commands: si [N], c, info r, x ADDR [N], b ADDR, w ADDR, q");
        }
    }
}
