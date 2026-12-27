#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "one_a64_disasm.h"
#include "one_elf.h"

typedef struct {
    const one_elf_t *obj;
    int symtab_idx;
} sym_ctx_t;

static int find_symtab(const one_elf_t *obj) {
    for (uint16_t i = 0; i < obj->ehdr.e_shnum; i++) {
        if (obj->shdrs[i].sh_type == ONE_SHT_SYMTAB) {
            return (int)i;
        }
    }
    return -1;
}

static const char *lookup_sym(void *vctx, uint64_t addr, uint64_t *off_out) {
    const sym_ctx_t *ctx = (const sym_ctx_t *)vctx;
    if (!ctx || ctx->symtab_idx < 0) return NULL;
    const one_elf_t *obj = ctx->obj;
    size_t n = one_elf_sym_count(obj, (uint32_t)ctx->symtab_idx);
    uint32_t strtab = obj->shdrs[ctx->symtab_idx].sh_link;
    const char *best = NULL;
    uint64_t best_val = 0;
    for (size_t i = 0; i < n; i++) {
        one_elf64_sym_t s;
        if (one_elf_get_sym(obj, (uint32_t)ctx->symtab_idx, i, &s) != 0) continue;
        if (s.st_shndx == ONE_SHN_UNDEF || s.st_shndx == ONE_SHN_ABS) continue;
        uint8_t stype = ONE_ELF64_ST_TYPE(s.st_info);
        if (stype == ONE_STT_FILE || stype == ONE_STT_SECTION) continue;
        const char *name = one_elf_str(obj, strtab, s.st_name);
        if (!name || !*name || (name[0] == '$' && (name[1] == 'x' || name[1] == 'd' || name[1] == 't'))) continue;
        if (addr >= s.st_value && (!best || s.st_value > best_val)) {
            best = name;
            best_val = s.st_value;
        }
    }
    if (best && off_out) *off_out = addr - best_val;
    return best;
}

static void print_sections(const one_elf_t *obj) {
    puts("Sections:");
    puts("Idx Name            Size     VMA              Type");
    for (uint16_t i = 0; i < obj->ehdr.e_shnum; i++) {
        const one_elf64_shdr_t *sh = &obj->shdrs[i];
        const char *type = "";
        if (sh->sh_flags & ONE_SHF_EXECINSTR) type = "TEXT";
        else if (sh->sh_type == ONE_SHT_NOBITS) type = "BSS";
        else if (sh->sh_flags & ONE_SHF_ALLOC) type = "DATA";
        printf("%3u %-15s %08llx %016llx %s\n",
               i, one_elf_sec_name(obj, i),
               (unsigned long long)sh->sh_size,
               (unsigned long long)sh->sh_addr,
               type);
    }
}

static void print_symtab(const one_elf_t *obj) {
    int symtab_idx = find_symtab(obj);
    if (symtab_idx < 0) return;
    puts("\nSYMBOL TABLE:");
    size_t n = one_elf_sym_count(obj, (uint32_t)symtab_idx);
    uint32_t strtab = obj->shdrs[symtab_idx].sh_link;
    for (size_t i = 1; i < n; i++) {
        one_elf64_sym_t s;
        if (one_elf_get_sym(obj, (uint32_t)symtab_idx, i, &s) != 0) continue;
        uint8_t stype = ONE_ELF64_ST_TYPE(s.st_info);
        uint8_t sbind = ONE_ELF64_ST_BIND(s.st_info);
        char bind_c = (sbind == ONE_STB_LOCAL) ? 'l' : (sbind == ONE_STB_GLOBAL) ? 'g' : (sbind == ONE_STB_WEAK) ? 'w' : ' ';
        char type_c = (stype == ONE_STT_FUNC) ? 'F' : (stype == ONE_STT_OBJECT) ? 'O' : (stype == ONE_STT_SECTION) ? 'd' : ' ';
        const char *sec = (s.st_shndx == ONE_SHN_UNDEF) ? "*UND*"
                        : (s.st_shndx == ONE_SHN_ABS)   ? "*ABS*"
                                                        : one_elf_sec_name(obj, s.st_shndx);
        const char *name = (stype == ONE_STT_SECTION) ? sec : one_elf_str(obj, strtab, s.st_name);
        if (s.st_shndx == ONE_SHN_UNDEF) {
            printf("%016llx         %s\t%016llx %s\n",
                   (unsigned long long)s.st_value, sec, (unsigned long long)s.st_size, name);
        } else {
            printf("%016llx %c     %c %s\t%016llx %s\n",
                   (unsigned long long)s.st_value, bind_c, type_c, sec, (unsigned long long)s.st_size, name);
        }
    }
}

static void print_relocs(const one_elf_t *obj) {
    for (uint16_t i = 0; i < obj->ehdr.e_shnum; i++) {
        const one_elf64_shdr_t *sh = &obj->shdrs[i];
        if (sh->sh_type != ONE_SHT_RELA) continue;
        const char *target_name = one_elf_sec_name(obj, sh->sh_info);
        printf("\nRELOCATION RECORDS FOR [%s]:\n", target_name);
        puts("OFFSET           TYPE                     VALUE");
        size_t n = one_elf_rela_count(obj, i);
        for (size_t j = 0; j < n; j++) {
            one_elf64_rela_t r;
            if (one_elf_get_rela(obj, i, j, &r) != 0) continue;
            uint32_t sym_idx = ONE_ELF64_R_SYM(r.r_info);
            uint32_t r_type = ONE_ELF64_R_TYPE(r.r_info);
            const char *sname = "";
            one_elf64_sym_t s;
            if (one_elf_get_sym(obj, sh->sh_link, sym_idx, &s) == 0) {
                if (ONE_ELF64_ST_TYPE(s.st_info) == ONE_STT_SECTION) {
                    sname = one_elf_sec_name(obj, s.st_shndx);
                } else {
                    sname = one_elf_str(obj, obj->shdrs[sh->sh_link].sh_link, s.st_name);
                }
            }
            printf("%016llx %-24s %s\n",
                   (unsigned long long)r.r_offset,
                   one_elf_aarch64_reloc_name(r_type),
                   sname);
        }
    }
}

static void print_disasm(const one_elf_t *obj, int show_raw, int show_addr) {
    sym_ctx_t ctx = {obj, find_symtab(obj)};
    for (uint16_t i = 0; i < obj->ehdr.e_shnum; i++) {
        const one_elf64_shdr_t *sh = &obj->shdrs[i];
        if (!(sh->sh_flags & ONE_SHF_EXECINSTR) || sh->sh_type == ONE_SHT_NOBITS) continue;
        size_t sz = 0;
        const uint8_t *data = one_elf_sec_data(obj, i, &sz);
        if (!data || sz == 0) continue;

        printf("\nDisassembly of section %s:\n", one_elf_sec_name(obj, i));
        for (size_t off = 0; off + 4 <= sz; off += 4) {
            uint64_t addr = sh->sh_addr + off;
            /* Print exact symbol label if one starts at this address. */
            if (ctx.symtab_idx >= 0) {
                size_t sn = one_elf_sym_count(obj, (uint32_t)ctx.symtab_idx);
                uint32_t strtab = obj->shdrs[ctx.symtab_idx].sh_link;
                for (size_t j = 1; j < sn; j++) {
                    one_elf64_sym_t s;
                    if (one_elf_get_sym(obj, (uint32_t)ctx.symtab_idx, j, &s) != 0) continue;
                    if (s.st_shndx != i || s.st_value != addr) continue;
                    uint8_t stype = ONE_ELF64_ST_TYPE(s.st_info);
                    if (stype == ONE_STT_FILE || stype == ONE_STT_SECTION) continue;
                    const char *name = one_elf_str(obj, strtab, s.st_name);
                    if (!name || !*name || (name[0] == '$' && (name[1] == 'x' || name[1] == 'd' || name[1] == 't'))) continue;
                    printf("\n%016llx <%s>:\n", (unsigned long long)addr, name);
                    break;
                }
            }
            uint32_t insn = (uint32_t)data[off] | ((uint32_t)data[off + 1] << 8) |
                            ((uint32_t)data[off + 2] << 16) | ((uint32_t)data[off + 3] << 24);
            char text[256];
            one_a64_disasm(insn, addr, text, sizeof(text), lookup_sym, &ctx);
            if (show_addr) printf("%8llx:\t", (unsigned long long)addr);
            if (show_raw) printf("%08x\t", insn);
            puts(text);
        }
    }
}

int main(int argc, char **argv) {
    int opt_d = 0, opt_h = 0, opt_t = 0, opt_r = 0;
    int show_raw = 1, show_addr = 1;
    const char *path = NULL;

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "--version") == 0) {
            puts("one-objdump version 0.1.0");
            return 0;
        } else if (strcmp(arg, "-d") == 0 || strcmp(arg, "--disassemble") == 0) {
            opt_d = 1;
        } else if (strcmp(arg, "-h") == 0 || strcmp(arg, "--section-headers") == 0) {
            opt_h = 1;
        } else if (strcmp(arg, "-t") == 0 || strcmp(arg, "--syms") == 0) {
            opt_t = 1;
        } else if (strcmp(arg, "-r") == 0 || strcmp(arg, "--reloc") == 0) {
            opt_r = 1;
        } else if (strcmp(arg, "--no-show-raw-insn") == 0) {
            show_raw = 0;
        } else if (strcmp(arg, "--no-leading-addr") == 0) {
            show_addr = 0;
        } else if (strncmp(arg, "--mattr=", 8) == 0) {
            /* Accepted and ignored. */
        } else if (arg[0] == '-' && arg[1] != '-' && arg[1] != '\0') {
            for (const char *p = arg + 1; *p; p++) {
                switch (*p) {
                case 'd': opt_d = 1; break;
                case 'h': opt_h = 1; break;
                case 't': opt_t = 1; break;
                case 'r': opt_r = 1; break;
                default:
                    fprintf(stderr, "one-objdump: error: unknown option '-%c'\n", *p);
                    return 1;
                }
            }
        } else if (!path) {
            path = arg;
        } else {
            fprintf(stderr, "one-objdump: error: unexpected argument '%s'\n", arg);
            return 1;
        }
    }

    if (!path) {
        fprintf(stderr, "usage: one-objdump [-d] [-h] [-t] [-r] [--no-show-raw-insn] [--no-leading-addr] <elf>\n");
        return 1;
    }

    one_elf_t obj;
    if (one_elf_open(&obj, path) != 0) {
        fprintf(stderr, "one-objdump: error: cannot read ELF64 file '%s'\n", path);
        return 1;
    }

    printf("\n%s:\tfile format elf64-littleaarch64\n\n", path);
    if (opt_h) print_sections(&obj);
    if (opt_t) print_symtab(&obj);
    if (opt_r) print_relocs(&obj);
    if (opt_d) print_disasm(&obj, show_raw, show_addr);

    one_elf_close(&obj);
    return 0;
}
