#ifndef ONE_ELF_H
#define ONE_ELF_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ELF64 constants (System V gABI & aaelf64). */
#define ONE_EI_NIDENT     16
#define ONE_ELFCLASS64    2
#define ONE_ELFDATA2LSB   1

#define ONE_ET_NONE       0
#define ONE_ET_REL        1
#define ONE_ET_EXEC       2
#define ONE_ET_DYN        3
#define ONE_ET_CORE       4

#define ONE_EM_AARCH64    183

#define ONE_PT_NULL       0
#define ONE_PT_LOAD       1
#define ONE_PT_DYNAMIC    2
#define ONE_PT_INTERP     3
#define ONE_PT_NOTE       4
#define ONE_PT_PHDR       6
#define ONE_PT_TLS        7
#define ONE_PT_GNU_EH_FRAME 0x6474e550u
#define ONE_PT_GNU_STACK  0x6474e551u
#define ONE_PT_GNU_RELRO  0x6474e552u

#define ONE_PF_X          0x1u
#define ONE_PF_W          0x2u
#define ONE_PF_R          0x4u

#define ONE_SHT_NULL      0
#define ONE_SHT_PROGBITS  1
#define ONE_SHT_SYMTAB    2
#define ONE_SHT_STRTAB    3
#define ONE_SHT_RELA      4
#define ONE_SHT_HASH      5
#define ONE_SHT_DYNAMIC   6
#define ONE_SHT_NOTE      7
#define ONE_SHT_NOBITS    8
#define ONE_SHT_REL       9
#define ONE_SHT_DYNSYM    11
#define ONE_SHT_INIT_ARRAY 14
#define ONE_SHT_FINI_ARRAY 15
#define ONE_SHT_PREINIT_ARRAY 16
#define ONE_SHT_GROUP     17
#define ONE_SHT_SYMTAB_SHNDX 18

#define ONE_SHF_WRITE     0x1ULL
#define ONE_SHF_ALLOC     0x2ULL
#define ONE_SHF_EXECINSTR 0x4ULL
#define ONE_SHF_MERGE     0x10ULL
#define ONE_SHF_STRINGS   0x20ULL
#define ONE_SHF_INFO_LINK 0x40ULL
#define ONE_SHF_LINK_ORDER 0x80ULL
#define ONE_SHF_OS_NONCONFORMING 0x100ULL
#define ONE_SHF_GROUP     0x200ULL
#define ONE_SHF_TLS       0x400ULL
#define ONE_SHF_COMPRESSED 0x800ULL
#define ONE_SHF_EXCLUDE   0x80000000ULL

#define ONE_SHN_UNDEF     0
#define ONE_SHN_ABS       0xfff1u
#define ONE_SHN_COMMON    0xfff2u

#define ONE_STB_LOCAL     0
#define ONE_STB_GLOBAL    1
#define ONE_STB_WEAK      2

#define ONE_STT_NOTYPE    0
#define ONE_STT_OBJECT    1
#define ONE_STT_FUNC      2
#define ONE_STT_SECTION   3
#define ONE_STT_FILE      4
#define ONE_STT_COMMON    5
#define ONE_STT_TLS       6

#define ONE_STV_DEFAULT   0
#define ONE_STV_INTERNAL  1
#define ONE_STV_HIDDEN    2
#define ONE_STV_PROTECTED 3

typedef struct {
    uint8_t  e_ident[ONE_EI_NIDENT];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;
    uint64_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} one_elf64_ehdr_t;

typedef struct {
    uint32_t p_type;
    uint32_t p_flags;
    uint64_t p_offset;
    uint64_t p_vaddr;
    uint64_t p_paddr;
    uint64_t p_filesz;
    uint64_t p_memsz;
    uint64_t p_align;
} one_elf64_phdr_t;

typedef struct {
    uint32_t sh_name;
    uint32_t sh_type;
    uint64_t sh_flags;
    uint64_t sh_addr;
    uint64_t sh_offset;
    uint64_t sh_size;
    uint32_t sh_link;
    uint32_t sh_info;
    uint64_t sh_addralign;
    uint64_t sh_entsize;
} one_elf64_shdr_t;

typedef struct {
    uint32_t st_name;
    uint8_t  st_info;
    uint8_t  st_other;
    uint16_t st_shndx;
    uint64_t st_value;
    uint64_t st_size;
} one_elf64_sym_t;

typedef struct {
    uint64_t r_offset;
    uint64_t r_info;
    int64_t  r_addend;
} one_elf64_rela_t;

#define ONE_ELF64_R_SYM(i)  ((uint32_t)((i) >> 32))
#define ONE_ELF64_R_TYPE(i) ((uint32_t)((i) & 0xffffffffu))
#define ONE_ELF64_ST_BIND(i) ((uint8_t)((i) >> 4))
#define ONE_ELF64_ST_TYPE(i) ((uint8_t)((i) & 0xfu))

typedef struct {
    uint8_t *data;
    size_t size;
    one_elf64_ehdr_t ehdr;
    one_elf64_phdr_t *phdrs;
    one_elf64_shdr_t *shdrs;
} one_elf_t;

int one_elf_open(one_elf_t *obj, const char *path);
void one_elf_close(one_elf_t *obj);

const char *one_elf_sec_name(const one_elf_t *obj, uint32_t sh_idx);
const uint8_t *one_elf_sec_data(const one_elf_t *obj, uint32_t sh_idx, size_t *size_out);
const char *one_elf_str(const one_elf_t *obj, uint32_t strtab_idx, uint32_t off);

size_t one_elf_sym_count(const one_elf_t *obj, uint32_t symtab_idx);
int one_elf_get_sym(const one_elf_t *obj, uint32_t symtab_idx, size_t idx, one_elf64_sym_t *out);

size_t one_elf_rela_count(const one_elf_t *obj, uint32_t rela_idx);
int one_elf_get_rela(const one_elf_t *obj, uint32_t rela_idx, size_t idx, one_elf64_rela_t *out);

const char *one_elf_aarch64_reloc_name(uint32_t r_type);
const char *one_elf_sh_type_name(uint32_t sh_type);
const char *one_elf_p_type_name(uint32_t p_type);
const char *one_elf_st_type_name(uint8_t st_type);
const char *one_elf_st_bind_name(uint8_t st_bind);
const char *one_elf_st_vis_name(uint8_t st_other);

#ifdef __cplusplus
}
#endif

#endif /* ONE_ELF_H */
