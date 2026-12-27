#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "one_elf.h"

static void print_ehdr(const one_elf_t *obj) {
    const one_elf64_ehdr_t *h = &obj->ehdr;
    puts("ELF Header:");
    fputs("  Magic:   ", stdout);
    for (int i = 0; i < ONE_EI_NIDENT; i++) {
        printf("%02x%c", h->e_ident[i], i + 1 < ONE_EI_NIDENT ? ' ' : '\n');
    }
    printf("  Class:                             %s\n", h->e_ident[4] == 2 ? "ELF64" : "ELF32");
    printf("  Data:                              %s\n",
           h->e_ident[5] == 1 ? "2's complement, little endian" : "2's complement, big endian");
    printf("  Version:                           %u (current)\n", h->e_ident[6]);
    printf("  OS/ABI:                            UNIX - System V\n");
    printf("  ABI Version:                       %u\n", h->e_ident[8]);
    const char *type_str = "UNKNOWN";
    switch (h->e_type) {
    case ONE_ET_REL:  type_str = "REL (Relocatable file)"; break;
    case ONE_ET_EXEC: type_str = "EXEC (Executable file)"; break;
    case ONE_ET_DYN:  type_str = "DYN (Shared object file)"; break;
    case ONE_ET_CORE: type_str = "CORE (Core file)"; break;
    }
    printf("  Type:                              %s\n", type_str);
    printf("  Machine:                           %s\n", h->e_machine == ONE_EM_AARCH64 ? "AArch64" : "Unknown");
    printf("  Version:                           0x%x\n", h->e_version);
    printf("  Entry point address:               0x%llx\n", (unsigned long long)h->e_entry);
    printf("  Start of program headers:          %llu (bytes into file)\n", (unsigned long long)h->e_phoff);
    printf("  Start of section headers:          %llu (bytes into file)\n", (unsigned long long)h->e_shoff);
    printf("  Flags:                             0x%x\n", h->e_flags);
    printf("  Size of this header:               %u (bytes)\n", h->e_ehsize);
    printf("  Size of program headers:           %u (bytes)\n", h->e_phentsize);
    printf("  Number of program headers:         %u\n", h->e_phnum);
    printf("  Size of section headers:           %u (bytes)\n", h->e_shentsize);
    printf("  Number of section headers:         %u\n", h->e_shnum);
    printf("  Section header string table index: %u\n", h->e_shstrndx);
}

static void fmt_sh_flags(uint64_t flags, char *out) {
    size_t k = 0;
    if (flags & ONE_SHF_WRITE)            out[k++] = 'W';
    if (flags & ONE_SHF_ALLOC)            out[k++] = 'A';
    if (flags & ONE_SHF_EXECINSTR)        out[k++] = 'X';
    if (flags & ONE_SHF_MERGE)            out[k++] = 'M';
    if (flags & ONE_SHF_STRINGS)          out[k++] = 'S';
    if (flags & ONE_SHF_INFO_LINK)        out[k++] = 'I';
    if (flags & ONE_SHF_LINK_ORDER)       out[k++] = 'L';
    if (flags & ONE_SHF_OS_NONCONFORMING) out[k++] = 'O';
    if (flags & ONE_SHF_GROUP)            out[k++] = 'G';
    if (flags & ONE_SHF_TLS)              out[k++] = 'T';
    if (flags & ONE_SHF_COMPRESSED)       out[k++] = 'C';
    if (flags & ONE_SHF_EXCLUDE)          out[k++] = 'E';
    out[k] = '\0';
}

static void print_shdrs(const one_elf_t *obj) {
    printf("There are %u section headers, starting at offset 0x%llx:\n\n",
           obj->ehdr.e_shnum, (unsigned long long)obj->ehdr.e_shoff);
    puts("Section Headers:");
    puts("  [Nr] Name              Type            Address          Off    Size   ES Flg Lk Inf Al");
    for (uint16_t i = 0; i < obj->ehdr.e_shnum; i++) {
        const one_elf64_shdr_t *sh = &obj->shdrs[i];
        char flg[16];
        fmt_sh_flags(sh->sh_flags, flg);
        printf("  [%2u] %-17s %-15s %016llx %06llx %06llx %02llx %3s %2u %3u %2llu\n",
               i, one_elf_sec_name(obj, i), one_elf_sh_type_name(sh->sh_type),
               (unsigned long long)sh->sh_addr, (unsigned long long)sh->sh_offset,
               (unsigned long long)sh->sh_size, (unsigned long long)sh->sh_entsize,
               flg, sh->sh_link, sh->sh_info, (unsigned long long)sh->sh_addralign);
    }
    puts("Key to Flags:");
    puts("  W (write), A (alloc), X (execute), M (merge), S (strings), I (info),");
    puts("  L (link order), O (extra OS processing required), G (group), T (TLS),");
    puts("  C (compressed), x (unknown), o (OS specific), E (exclude),");
    puts("  R (retain), y (purecode), p (processor specific)");
}

static void print_relocs(const one_elf_t *obj) {
    for (uint16_t i = 0; i < obj->ehdr.e_shnum; i++) {
        const one_elf64_shdr_t *sh = &obj->shdrs[i];
        if (sh->sh_type != ONE_SHT_RELA) continue;
        size_t n = one_elf_rela_count(obj, i);
        printf("\nRelocation section '%s' at offset 0x%llx contains %zu entries:\n",
               one_elf_sec_name(obj, i), (unsigned long long)sh->sh_offset, n);
        puts("    Offset             Info             Type               Symbol's Value  Symbol's Name + Addend");
        for (size_t j = 0; j < n; j++) {
            one_elf64_rela_t r;
            if (one_elf_get_rela(obj, i, j, &r) != 0) continue;
            uint32_t sym_idx = ONE_ELF64_R_SYM(r.r_info);
            uint32_t r_type = ONE_ELF64_R_TYPE(r.r_info);
            one_elf64_sym_t sym;
            memset(&sym, 0, sizeof(sym));
            const char *sname = "";
            if (one_elf_get_sym(obj, sh->sh_link, sym_idx, &sym) == 0) {
                if (ONE_ELF64_ST_TYPE(sym.st_info) == ONE_STT_SECTION) {
                    sname = one_elf_sec_name(obj, sym.st_shndx);
                } else {
                    sname = one_elf_str(obj, obj->shdrs[sh->sh_link].sh_link, sym.st_name);
                }
            }
            printf("%016llx  %016llx %-28s %016llx %s %c %lld\n",
                   (unsigned long long)r.r_offset, (unsigned long long)r.r_info,
                   one_elf_aarch64_reloc_name(r_type), (unsigned long long)sym.st_value,
                   sname, r.r_addend < 0 ? '-' : '+',
                   (long long)(r.r_addend < 0 ? -r.r_addend : r.r_addend));
        }
    }
}

static void print_syms(const one_elf_t *obj) {
    for (uint16_t i = 0; i < obj->ehdr.e_shnum; i++) {
        const one_elf64_shdr_t *sh = &obj->shdrs[i];
        if (sh->sh_type != ONE_SHT_SYMTAB && sh->sh_type != ONE_SHT_DYNSYM) continue;
        size_t n = one_elf_sym_count(obj, i);
        printf("\nSymbol table '%s' contains %zu entries:\n", one_elf_sec_name(obj, i), n);
        puts("   Num:    Value          Size Type    Bind   Vis       Ndx Name");
        for (size_t j = 0; j < n; j++) {
            one_elf64_sym_t s;
            if (one_elf_get_sym(obj, i, j, &s) != 0) continue;
            uint8_t stype = ONE_ELF64_ST_TYPE(s.st_info);
            uint8_t sbind = ONE_ELF64_ST_BIND(s.st_info);
            const char *name = (stype == ONE_STT_SECTION)
                                   ? one_elf_sec_name(obj, s.st_shndx)
                                   : one_elf_str(obj, sh->sh_link, s.st_name);
            char ndx[16];
            if (s.st_shndx == ONE_SHN_UNDEF) {
                strcpy(ndx, "UND");
            } else if (s.st_shndx == ONE_SHN_ABS) {
                strcpy(ndx, "ABS");
            } else if (s.st_shndx == ONE_SHN_COMMON) {
                strcpy(ndx, "COM");
            } else {
                snprintf(ndx, sizeof(ndx), "%3u", s.st_shndx);
            }
            printf("%6zu: %016llx %5llu %-7s %-6s %-8s %4s %s\n",
                   j, (unsigned long long)s.st_value, (unsigned long long)s.st_size,
                   one_elf_st_type_name(stype), one_elf_st_bind_name(sbind),
                   one_elf_st_vis_name(s.st_other), ndx, name);
        }
    }
}

static int sec_in_seg(const one_elf64_shdr_t *sh, const one_elf64_phdr_t *ph) {
    if (!(sh->sh_flags & ONE_SHF_ALLOC)) return 0;
    if (ph->p_type == ONE_PT_GNU_STACK || ph->p_type == ONE_PT_PHDR) return 0;
    uint64_t s_start = sh->sh_addr;
    uint64_t s_end = s_start + sh->sh_size;
    uint64_t p_start = ph->p_vaddr;
    uint64_t p_end = p_start + ph->p_memsz;
    if (sh->sh_type == ONE_SHT_NOBITS) {
        return s_start >= p_start && s_end <= p_end;
    }
    return s_start >= p_start && s_end <= p_start + ph->p_filesz;
}

static void print_phdrs(const one_elf_t *obj) {
    const one_elf64_ehdr_t *h = &obj->ehdr;
    const char *type_str = (h->e_type == ONE_ET_EXEC) ? "EXEC (Executable file)"
                         : (h->e_type == ONE_ET_DYN)  ? "DYN (Shared object file)"
                         : (h->e_type == ONE_ET_REL)  ? "REL (Relocatable file)"
                                                      : "UNKNOWN";
    printf("\nElf file type is %s\n", type_str);
    printf("Entry point 0x%llx\n", (unsigned long long)h->e_entry);
    printf("There are %u program headers, starting at offset %llu\n\n",
           h->e_phnum, (unsigned long long)h->e_phoff);
    puts("Program Headers:");
    puts("  Type           Offset   VirtAddr           PhysAddr           FileSiz  MemSiz   Flg Align");
    for (uint16_t i = 0; i < h->e_phnum; i++) {
        const one_elf64_phdr_t *p = &obj->phdrs[i];
        char flg[4] = {
            (p->p_flags & ONE_PF_R) ? 'R' : ' ',
            (p->p_flags & ONE_PF_W) ? 'W' : ' ',
            (p->p_flags & ONE_PF_X) ? 'E' : ' ',
            '\0'
        };
        printf("  %-14s 0x%06llx 0x%016llx 0x%016llx 0x%06llx 0x%06llx %s 0x%llx\n",
               one_elf_p_type_name(p->p_type),
               (unsigned long long)p->p_offset, (unsigned long long)p->p_vaddr,
               (unsigned long long)p->p_paddr, (unsigned long long)p->p_filesz,
               (unsigned long long)p->p_memsz, flg, (unsigned long long)p->p_align);
    }

    puts("\n Section to Segment mapping:");
    puts("  Segment Sections...");
    for (uint16_t i = 0; i < h->e_phnum; i++) {
        printf("   %02u     ", i);
        for (uint16_t j = 1; j < h->e_shnum; j++) {
            if (sec_in_seg(&obj->shdrs[j], &obj->phdrs[i])) {
                printf("%s ", one_elf_sec_name(obj, j));
            }
        }
        putchar('\n');
    }
    int has_none = 0;
    for (uint16_t j = 1; j < h->e_shnum; j++) {
        int mapped = 0;
        for (uint16_t i = 0; i < h->e_phnum; i++) {
            if (sec_in_seg(&obj->shdrs[j], &obj->phdrs[i])) {
                mapped = 1;
                break;
            }
        }
        if (!mapped) {
            if (!has_none) {
                fputs("   None   ", stdout);
                has_none = 1;
            }
            printf("%s ", one_elf_sec_name(obj, j));
        }
    }
    if (has_none) putchar('\n');
}

int main(int argc, char **argv) {
    int opt_h = 0, opt_S = 0, opt_s = 0, opt_r = 0, opt_l = 0;
    const char *path = NULL;

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "--version") == 0) {
            puts("one-readelf version 0.1.0");
            return 0;
        } else if (arg[0] == '-' && arg[1] != '-' && arg[1] != '\0') {
            for (const char *p = arg + 1; *p; p++) {
                switch (*p) {
                case 'h': opt_h = 1; break;
                case 'S': opt_S = 1; break;
                case 's': opt_s = 1; break;
                case 'r': opt_r = 1; break;
                case 'l': opt_l = 1; break;
                case 'a': opt_h = opt_S = opt_s = opt_r = opt_l = 1; break;
                default:
                    fprintf(stderr, "one-readelf: error: unknown option '-%c'\n", *p);
                    return 1;
                }
            }
        } else if (strcmp(arg, "-h") == 0 || strcmp(arg, "--file-header") == 0) {
            opt_h = 1;
        } else if (strcmp(arg, "--section-headers") == 0 || strcmp(arg, "--sections") == 0) {
            opt_S = 1;
        } else if (strcmp(arg, "--symbols") == 0 || strcmp(arg, "--syms") == 0) {
            opt_s = 1;
        } else if (strcmp(arg, "--relocs") == 0) {
            opt_r = 1;
        } else if (strcmp(arg, "--program-headers") == 0 || strcmp(arg, "--segments") == 0) {
            opt_l = 1;
        } else if (!path) {
            path = arg;
        } else {
            fprintf(stderr, "one-readelf: error: unexpected argument '%s'\n", arg);
            return 1;
        }
    }

    if (!path) {
        fprintf(stderr, "usage: one-readelf [-h] [-S] [-s] [-r] [-l] <elf>\n");
        return 1;
    }

    one_elf_t obj;
    if (one_elf_open(&obj, path) != 0) {
        fprintf(stderr, "one-readelf: error: cannot read ELF64 file '%s'\n", path);
        return 1;
    }

    if (opt_h) print_ehdr(&obj);
    if (opt_S) print_shdrs(&obj);
    if (opt_r) print_relocs(&obj);
    if (opt_s) print_syms(&obj);
    if (opt_l) print_phdrs(&obj);

    one_elf_close(&obj);
    return 0;
}
