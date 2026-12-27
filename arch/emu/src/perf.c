#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "emu_internal.h"

typedef struct {
    int enabled;
    uint32_t sets;
    uint32_t ways;
    uint32_t line_size;
    uint32_t line_shift;
    uint64_t access;
    uint64_t miss;
    uint64_t writeback;
    uint64_t *tags;
    uint8_t  *valid;
    uint8_t  *dirty;
    uint64_t *lru;
    uint64_t clock;
} cache_sim_t;

typedef enum {
    BP_NONE = 0,
    BP_TAKEN,
    BP_NOTTAKEN,
    BP_BIMODAL,
    BP_GSHARE
} bp_kind_t;

typedef struct {
    int enabled;
    cache_sim_t l1i;
    cache_sim_t l1d;
    cache_sim_t l2;
    bp_kind_t bp_kind;
    uint32_t bp_bits;
    uint32_t bp_mask;
    uint32_t ghr;
    uint8_t *pht;
    uint64_t bp_branch;
    uint64_t bp_mispred;
    double start_sec;
} emu_perf_t;

static double now_sec(void) {
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static uint32_t log2_u32(uint32_t x) {
    uint32_t s = 0;
    while ((1u << s) < x && s < 31u) s++;
    return s;
}

static int parse_size_u32(const char *s, uint32_t *out) {
    char *end = NULL;
    unsigned long v = strtoul(s, &end, 0);
    if (end == s) return -1;
    if (*end == 'k' || *end == 'K') { v *= 1024ul; end++; }
    else if (*end == 'm' || *end == 'M') { v *= 1024ul * 1024ul; end++; }
    *out = (uint32_t)v;
    return (*end == '\0' || *end == ':') ? 0 : -1;
}

static int cache_init(cache_sim_t *c, const char *spec) {
    uint32_t size = 0, ways = 0, line = 0;
    if (parse_size_u32(spec, &size) != 0) return -1;
    const char *p = strchr(spec, ':');
    if (!p) return -1;
    ways = (uint32_t)strtoul(p + 1, NULL, 0);
    p = strchr(p + 1, ':');
    if (!p) return -1;
    line = (uint32_t)strtoul(p + 1, NULL, 0);
    if (size == 0 || ways == 0 || line == 0) return -1;
    uint32_t sets = size / (ways * line);
    if (sets == 0) return -1;

    free(c->tags); free(c->valid); free(c->dirty); free(c->lru);
    memset(c, 0, sizeof(*c));
    size_t n = (size_t)sets * (size_t)ways;
    c->tags  = (uint64_t *)calloc(n, sizeof(uint64_t));
    c->valid = (uint8_t  *)calloc(n, sizeof(uint8_t));
    c->dirty = (uint8_t  *)calloc(n, sizeof(uint8_t));
    c->lru   = (uint64_t *)calloc(n, sizeof(uint64_t));
    if (!c->tags || !c->valid || !c->dirty || !c->lru) return -1;
    c->enabled = 1;
    c->sets = sets;
    c->ways = ways;
    c->line_size = line;
    c->line_shift = log2_u32(line);
    return 0;
}

static void cache_free(cache_sim_t *c) {
    free(c->tags); free(c->valid); free(c->dirty); free(c->lru);
    memset(c, 0, sizeof(*c));
}

/* Returns 1 on hit, 0 on miss. */
static int cache_access(cache_sim_t *c, uint64_t addr, int is_write) {
    if (!c->enabled) return 1;
    c->access++;
    c->clock++;
    uint64_t line_addr = addr >> c->line_shift;
    uint32_t set = (uint32_t)(line_addr % c->sets);
    uint64_t tag = line_addr / c->sets;
    size_t base = (size_t)set * (size_t)c->ways;

    uint32_t victim = 0;
    uint64_t oldest = UINT64_MAX;
    for (uint32_t w = 0; w < c->ways; w++) {
        size_t i = base + w;
        if (c->valid[i] && c->tags[i] == tag) {
            c->lru[i] = c->clock;
            if (is_write) c->dirty[i] = 1;
            return 1;
        }
        if (!c->valid[i]) {
            victim = w;
            oldest = 0;
        } else if (oldest != 0 && c->lru[i] < oldest) {
            oldest = c->lru[i];
            victim = w;
        }
    }

    c->miss++;
    size_t vi = base + victim;
    if (c->valid[vi] && c->dirty[vi]) c->writeback++;
    c->valid[vi] = 1;
    c->tags[vi] = tag;
    c->dirty[vi] = (uint8_t)(is_write ? 1 : 0);
    c->lru[vi] = c->clock;
    return 0;
}

static emu_perf_t *perf_ensure(one_emu_t *e) {
    if (!e->perf) {
        emu_perf_t *p = (emu_perf_t *)calloc(1, sizeof(*p));
        if (!p) return NULL;
        e->perf = p;
    }
    return (emu_perf_t *)e->perf;
}

void emu_perf_enable(one_emu_t *e) {
    emu_perf_t *p = perf_ensure(e);
    if (p) {
        p->enabled = 1;
        p->start_sec = now_sec();
    }
}

int emu_perf_config_cache(one_emu_t *e, const char *spec) {
    emu_perf_t *p = perf_ensure(e);
    if (!p || !spec) return -1;
    if (strncmp(spec, "l1d=", 4) == 0) return cache_init(&p->l1d, spec + 4);
    if (strncmp(spec, "l1i=", 4) == 0) return cache_init(&p->l1i, spec + 4);
    if (strncmp(spec, "l2=",  3) == 0) return cache_init(&p->l2,  spec + 3);
    return -1;
}

int emu_perf_config_bp(one_emu_t *e, const char *spec) {
    emu_perf_t *p = perf_ensure(e);
    if (!p || !spec) return -1;
    free(p->pht);
    p->pht = NULL;
    p->ghr = 0;

    if (strcmp(spec, "taken") == 0) { p->bp_kind = BP_TAKEN; return 0; }
    if (strcmp(spec, "nottaken") == 0 || strcmp(spec, "static") == 0) { p->bp_kind = BP_NOTTAKEN; return 0; }
    if (strncmp(spec, "bimodal:", 8) == 0 || strncmp(spec, "gshare:", 7) == 0) {
        int is_gshare = (spec[0] == 'g');
        uint32_t bits = (uint32_t)strtoul(spec + (is_gshare ? 7 : 8), NULL, 0);
        if (bits == 0 || bits > 20) return -1;
        size_t n = (size_t)1u << bits;
        p->pht = (uint8_t *)malloc(n);
        if (!p->pht) return -1;
        memset(p->pht, 2, n); /* weakly taken */
        p->bp_kind = is_gshare ? BP_GSHARE : BP_BIMODAL;
        p->bp_bits = bits;
        p->bp_mask = (uint32_t)(n - 1u);
        return 0;
    }
    return -1;
}

void emu_perf_dmem(one_emu_t *e, uint64_t paddr, int is_write) {
    emu_perf_t *p = (emu_perf_t *)e->perf;
    if (!p || !p->enabled) return;
    if (!cache_access(&p->l1d, paddr, is_write) && p->l2.enabled) {
        (void)cache_access(&p->l2, paddr, is_write);
    }
}

void emu_perf_branch(one_emu_t *e, uint64_t pc, int taken) {
    emu_perf_t *p = (emu_perf_t *)e->perf;
    if (!p || !p->enabled) return;
    p->bp_branch++;
    int pred = 0;
    if (p->bp_kind == BP_TAKEN) {
        pred = 1;
    } else if (p->bp_kind == BP_NOTTAKEN) {
        pred = 0;
    } else if ((p->bp_kind == BP_BIMODAL || p->bp_kind == BP_GSHARE) && p->pht) {
        uint32_t idx = (uint32_t)(pc >> 2) & p->bp_mask;
        if (p->bp_kind == BP_GSHARE) idx ^= (p->ghr & p->bp_mask);
        pred = (p->pht[idx] >= 2u) ? 1 : 0;
        if (taken) {
            if (p->pht[idx] < 3u) p->pht[idx]++;
        } else {
            if (p->pht[idx] > 0u) p->pht[idx]--;
        }
        p->ghr = ((p->ghr << 1) | (uint32_t)(taken ? 1 : 0)) & p->bp_mask;
    }
    if (pred != (taken ? 1 : 0)) {
        p->bp_mispred++;
    }
}

void emu_perf_report(one_emu_t *e, FILE *fp) {
    emu_perf_t *p = (emu_perf_t *)e->perf;
    if (!p || !p->enabled || !fp) return;
    uint64_t cycles = e->insn_count + p->l1d.miss * 10ULL + p->l2.miss * 40ULL + p->bp_mispred * 3ULL;
    fprintf(fp, "perf.insns %llu\n", (unsigned long long)e->insn_count);
    fprintf(fp, "perf.l1d.access %llu\n", (unsigned long long)p->l1d.access);
    fprintf(fp, "perf.l1d.miss %llu\n", (unsigned long long)p->l1d.miss);
    if (p->l2.enabled) {
        fprintf(fp, "perf.l2.access %llu\n", (unsigned long long)p->l2.access);
        fprintf(fp, "perf.l2.miss %llu\n", (unsigned long long)p->l2.miss);
    }
    fprintf(fp, "perf.bp.branch %llu\n", (unsigned long long)p->bp_branch);
    fprintf(fp, "perf.bp.mispred %llu\n", (unsigned long long)p->bp_mispred);
    fprintf(fp, "perf.cycles %llu\n", (unsigned long long)cycles);
    double elapsed = now_sec() - p->start_sec;
    double mips = (elapsed > 1e-9) ? ((double)e->insn_count / (elapsed * 1e6)) : 0.0;
    fprintf(fp, "perf.mips %.2f\n", mips);
}

void emu_perf_free(one_emu_t *e) {
    emu_perf_t *p = (emu_perf_t *)e->perf;
    if (!p) return;
    cache_free(&p->l1i);
    cache_free(&p->l1d);
    cache_free(&p->l2);
    free(p->pht);
    free(p);
    e->perf = NULL;
}
