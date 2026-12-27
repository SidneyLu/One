#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "one_elf.h"

static uint16_t rd16le(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd32le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t rd64le(const uint8_t *p) {
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) {
        v |= ((uint64_t)p[i]) << (i * 8);
    }
    return v;
}

int one_elf_open(one_elf_t *obj, const char *path) {
    memset(obj, 0, sizeof(*obj));
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return -1;
    }
    fseek(fp, 0, SEEK_END);
    long fsz = ftell(fp);
    if (fsz < 64) {
        fclose(fp);
        return -1;
    }
    fseek(fp, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc((size_t)fsz);
    if (!buf || fread(buf, 1, (size_t)fsz, fp) != (size_t)fsz) {
        free(buf);
        fclose(fp);
        return -1;
    }
    fclose(fp);

    if (buf[0] != 0x7f || buf[1] != 'E' || buf[2] != 'L' || buf[3] != 'F' ||
        buf[4] != ONE_ELFCLASS64 || buf[5] != ONE_ELFDATA2LSB) {
        free(buf);
        return -1;
    }

    obj->data = buf;
    obj->size = (size_t)fsz;

    memcpy(obj->ehdr.e_ident, buf, ONE_EI_NIDENT);
    obj->ehdr.e_type = rd16le(buf + 16);
    obj->ehdr.e_machine = rd16le(buf + 18);
    obj->ehdr.e_version = rd32le(buf + 20);
    obj->ehdr.e_entry = rd64le(buf + 24);
    obj->ehdr.e_phoff = rd64le(buf + 32);
    obj->ehdr.e_shoff = rd64le(buf + 40);
    obj->ehdr.e_flags = rd32le(buf + 48);
    obj->ehdr.e_ehsize = rd16le(buf + 52);
    obj->ehdr.e_phentsize = rd16le(buf + 54);
    obj->ehdr.e_phnum = rd16le(buf + 56);
    obj->ehdr.e_shentsize = rd16le(buf + 58);
    obj->ehdr.e_shnum = rd16le(buf + 60);
    obj->ehdr.e_shstrndx = rd16le(buf + 62);

    if (obj->ehdr.e_phnum > 0) {
        if (obj->ehdr.e_phentsize < 56 ||
            obj->ehdr.e_phoff + (uint64_t)obj->ehdr.e_phnum * obj->ehdr.e_phentsize > obj->size) {
            one_elf_close(obj);
            return -1;
        }
        obj->phdrs = (one_elf64_phdr_t *)calloc(obj->ehdr.e_phnum, sizeof(*obj->phdrs));
        if (!obj->phdrs) {
            one_elf_close(obj);
            return -1;
        }
        for (uint16_t i = 0; i < obj->ehdr.e_phnum; i++) {
            const uint8_t *p = buf + obj->ehdr.e_phoff + (uint64_t)i * obj->ehdr.e_phentsize;
            obj->phdrs[i].p_type = rd32le(p + 0);
            obj->phdrs[i].p_flags = rd32le(p + 4);
            obj->phdrs[i].p_offset = rd64le(p + 8);
            obj->phdrs[i].p_vaddr = rd64le(p + 16);
            obj->phdrs[i].p_paddr = rd64le(p + 24);
            obj->phdrs[i].p_filesz = rd64le(p + 32);
            obj->phdrs[i].p_memsz = rd64le(p + 40);
            obj->phdrs[i].p_align = rd64le(p + 48);
        }
    }

    if (obj->ehdr.e_shnum > 0) {
        if (obj->ehdr.e_shentsize < 64 ||
            obj->ehdr.e_shoff + (uint64_t)obj->ehdr.e_shnum * obj->ehdr.e_shentsize > obj->size) {
            one_elf_close(obj);
            return -1;
        }
        obj->shdrs = (one_elf64_shdr_t *)calloc(obj->ehdr.e_shnum, sizeof(*obj->shdrs));
        if (!obj->shdrs) {
            one_elf_close(obj);
            return -1;
        }
        for (uint16_t i = 0; i < obj->ehdr.e_shnum; i++) {
            const uint8_t *s = buf + obj->ehdr.e_shoff + (uint64_t)i * obj->ehdr.e_shentsize;
            obj->shdrs[i].sh_name = rd32le(s + 0);
            obj->shdrs[i].sh_type = rd32le(s + 4);
            obj->shdrs[i].sh_flags = rd64le(s + 8);
            obj->shdrs[i].sh_addr = rd64le(s + 16);
            obj->shdrs[i].sh_offset = rd64le(s + 24);
            obj->shdrs[i].sh_size = rd64le(s + 32);
            obj->shdrs[i].sh_link = rd32le(s + 40);
            obj->shdrs[i].sh_info = rd32le(s + 44);
            obj->shdrs[i].sh_addralign = rd64le(s + 48);
            obj->shdrs[i].sh_entsize = rd64le(s + 56);
        }
    }

    return 0;
}

void one_elf_close(one_elf_t *obj) {
    if (!obj) return;
    free(obj->phdrs);
    free(obj->shdrs);
    free(obj->data);
    memset(obj, 0, sizeof(*obj));
}

const char *one_elf_str(const one_elf_t *obj, uint32_t strtab_idx, uint32_t off) {
    if (!obj || strtab_idx >= obj->ehdr.e_shnum) return "";
    const one_elf64_shdr_t *sh = &obj->shdrs[strtab_idx];
    if (sh->sh_offset + sh->sh_size > obj->size || off >= sh->sh_size) return "";
    return (const char *)(obj->data + sh->sh_offset + off);
}

const char *one_elf_sec_name(const one_elf_t *obj, uint32_t sh_idx) {
    if (!obj || sh_idx >= obj->ehdr.e_shnum) return "";
    return one_elf_str(obj, obj->ehdr.e_shstrndx, obj->shdrs[sh_idx].sh_name);
}

const uint8_t *one_elf_sec_data(const one_elf_t *obj, uint32_t sh_idx, size_t *size_out) {
    if (!obj || sh_idx >= obj->ehdr.e_shnum) return NULL;
    const one_elf64_shdr_t *sh = &obj->shdrs[sh_idx];
    if (sh->sh_type == ONE_SHT_NOBITS || sh->sh_offset + sh->sh_size > obj->size) {
        if (size_out) *size_out = 0;
        return NULL;
    }
    if (size_out) *size_out = (size_t)sh->sh_size;
    return obj->data + sh->sh_offset;
}

size_t one_elf_sym_count(const one_elf_t *obj, uint32_t symtab_idx) {
    if (!obj || symtab_idx >= obj->ehdr.e_shnum) return 0;
    const one_elf64_shdr_t *sh = &obj->shdrs[symtab_idx];
    if (sh->sh_entsize < 24 || sh->sh_offset + sh->sh_size > obj->size) return 0;
    return (size_t)(sh->sh_size / sh->sh_entsize);
}

int one_elf_get_sym(const one_elf_t *obj, uint32_t symtab_idx, size_t idx, one_elf64_sym_t *out) {
    if (idx >= one_elf_sym_count(obj, symtab_idx)) return -1;
    const one_elf64_shdr_t *sh = &obj->shdrs[symtab_idx];
    const uint8_t *p = obj->data + sh->sh_offset + idx * sh->sh_entsize;
    out->st_name = rd32le(p + 0);
    out->st_info = p[4];
    out->st_other = p[5];
    out->st_shndx = rd16le(p + 6);
    out->st_value = rd64le(p + 8);
    out->st_size = rd64le(p + 16);
    return 0;
}

size_t one_elf_rela_count(const one_elf_t *obj, uint32_t rela_idx) {
    if (!obj || rela_idx >= obj->ehdr.e_shnum) return 0;
    const one_elf64_shdr_t *sh = &obj->shdrs[rela_idx];
    if (sh->sh_entsize < 24 || sh->sh_offset + sh->sh_size > obj->size) return 0;
    return (size_t)(sh->sh_size / sh->sh_entsize);
}

int one_elf_get_rela(const one_elf_t *obj, uint32_t rela_idx, size_t idx, one_elf64_rela_t *out) {
    if (idx >= one_elf_rela_count(obj, rela_idx)) return -1;
    const one_elf64_shdr_t *sh = &obj->shdrs[rela_idx];
    const uint8_t *p = obj->data + sh->sh_offset + idx * sh->sh_entsize;
    out->r_offset = rd64le(p + 0);
    out->r_info = rd64le(p + 8);
    out->r_addend = (int64_t)rd64le(p + 16);
    return 0;
}

const char *one_elf_aarch64_reloc_name(uint32_t r_type) {
    switch (r_type) {
    case 0:   return "R_AARCH64_NONE";
    case 257: return "R_AARCH64_ABS64";
    case 258: return "R_AARCH64_ABS32";
    case 259: return "R_AARCH64_ABS16";
    case 260: return "R_AARCH64_PREL64";
    case 261: return "R_AARCH64_PREL32";
    case 262: return "R_AARCH64_PREL16";
    case 263: return "R_AARCH64_MOVW_UABS_G0";
    case 264: return "R_AARCH64_MOVW_UABS_G0_NC";
    case 265: return "R_AARCH64_MOVW_UABS_G1";
    case 266: return "R_AARCH64_MOVW_UABS_G1_NC";
    case 267: return "R_AARCH64_MOVW_UABS_G2";
    case 268: return "R_AARCH64_MOVW_UABS_G2_NC";
    case 269: return "R_AARCH64_MOVW_UABS_G3";
    case 273: return "R_AARCH64_LD_PREL_LO19";
    case 274: return "R_AARCH64_ADR_PREL_LO21";
    case 275: return "R_AARCH64_ADR_PREL_PG_HI21";
    case 276: return "R_AARCH64_ADR_PREL_PG_HI21_NC";
    case 277: return "R_AARCH64_ADD_ABS_LO12_NC";
    case 278: return "R_AARCH64_LDST8_ABS_LO12_NC";
    case 279: return "R_AARCH64_TSTBR14";
    case 280: return "R_AARCH64_CONDBR19";
    case 282: return "R_AARCH64_JUMP26";
    case 283: return "R_AARCH64_CALL26";
    case 284: return "R_AARCH64_LDST16_ABS_LO12_NC";
    case 285: return "R_AARCH64_LDST32_ABS_LO12_NC";
    case 286: return "R_AARCH64_LDST64_ABS_LO12_NC";
    case 299: return "R_AARCH64_LDST128_ABS_LO12_NC";
    case 311: return "R_AARCH64_ADR_GOT_PAGE";
    case 312: return "R_AARCH64_LD64_GOT_LO12_NC";
    default:  return "R_AARCH64_UNKNOWN";
    }
}

const char *one_elf_sh_type_name(uint32_t sh_type) {
    switch (sh_type) {
    case ONE_SHT_NULL:          return "NULL";
    case ONE_SHT_PROGBITS:      return "PROGBITS";
    case ONE_SHT_SYMTAB:        return "SYMTAB";
    case ONE_SHT_STRTAB:        return "STRTAB";
    case ONE_SHT_RELA:          return "RELA";
    case ONE_SHT_HASH:          return "HASH";
    case ONE_SHT_DYNAMIC:       return "DYNAMIC";
    case ONE_SHT_NOTE:          return "NOTE";
    case ONE_SHT_NOBITS:        return "NOBITS";
    case ONE_SHT_REL:           return "REL";
    case ONE_SHT_DYNSYM:        return "DYNSYM";
    case ONE_SHT_INIT_ARRAY:    return "INIT_ARRAY";
    case ONE_SHT_FINI_ARRAY:    return "FINI_ARRAY";
    case ONE_SHT_PREINIT_ARRAY: return "PREINIT_ARRAY";
    case ONE_SHT_GROUP:         return "GROUP";
    case ONE_SHT_SYMTAB_SHNDX:  return "SYMTAB_SHNDX";
    default:                    return "UNKNOWN";
    }
}

const char *one_elf_p_type_name(uint32_t p_type) {
    switch (p_type) {
    case ONE_PT_NULL:         return "NULL";
    case ONE_PT_LOAD:         return "LOAD";
    case ONE_PT_DYNAMIC:      return "DYNAMIC";
    case ONE_PT_INTERP:       return "INTERP";
    case ONE_PT_NOTE:         return "NOTE";
    case ONE_PT_PHDR:         return "PHDR";
    case ONE_PT_TLS:          return "TLS";
    case ONE_PT_GNU_EH_FRAME: return "GNU_EH_FRAME";
    case ONE_PT_GNU_STACK:    return "GNU_STACK";
    case ONE_PT_GNU_RELRO:    return "GNU_RELRO";
    default:                  return "UNKNOWN";
    }
}

const char *one_elf_st_type_name(uint8_t st_type) {
    switch (st_type) {
    case ONE_STT_NOTYPE:  return "NOTYPE";
    case ONE_STT_OBJECT:  return "OBJECT";
    case ONE_STT_FUNC:    return "FUNC";
    case ONE_STT_SECTION: return "SECTION";
    case ONE_STT_FILE:    return "FILE";
    case ONE_STT_COMMON:  return "COMMON";
    case ONE_STT_TLS:     return "TLS";
    default:              return "UNKNOWN";
    }
}

const char *one_elf_st_bind_name(uint8_t st_bind) {
    switch (st_bind) {
    case ONE_STB_LOCAL:  return "LOCAL";
    case ONE_STB_GLOBAL: return "GLOBAL";
    case ONE_STB_WEAK:   return "WEAK";
    default:             return "UNKNOWN";
    }
}

const char *one_elf_st_vis_name(uint8_t st_other) {
    switch (st_other & 0x3u) {
    case ONE_STV_DEFAULT:   return "DEFAULT";
    case ONE_STV_INTERNAL:  return "INTERNAL";
    case ONE_STV_HIDDEN:    return "HIDDEN";
    case ONE_STV_PROTECTED: return "PROTECTED";
    default:                return "UNKNOWN";
    }
}
