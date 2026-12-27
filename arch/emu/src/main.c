#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "emu_internal.h"

static void usage(void) {
    fputs("usage: one-emu --system X.elf [--mem SIZE] [--semihosting] [--trace-commit F] [--max-insns N]\n"
          "               [--debug] [--itrace] [--ftrace] [--gdb tcp:PORT]\n"
          "       one-emu --user X.elf [ARGS...] [--trace-commit F] [--max-insns N]\n"
          "       one-emu --version\n",
          stderr);
}

static int parse_size(const char *s, uint64_t *out) {
    if (!s || !*s) {
        return -1;
    }
    errno = 0;
    char *end = NULL;
    unsigned long long val = strtoull(s, &end, 0);
    if (errno != 0 || end == s) {
        return -1;
    }
    uint64_t mult = 1;
    if (*end != '\0') {
        if (end[1] != '\0') {
            return -1;
        }
        switch (*end) {
        case 'k':
        case 'K': mult = 1024ULL; break;
        case 'm':
        case 'M': mult = 1024ULL * 1024; break;
        case 'g':
        case 'G': mult = 1024ULL * 1024 * 1024; break;
        default: return -1;
        }
    }
    *out = (uint64_t)val * mult;
    return 0;
}

static int parse_u64(const char *s, uint64_t *out) {
    if (!s || !*s) {
        return -1;
    }
    errno = 0;
    char *end = NULL;
    unsigned long long val = strtoull(s, &end, 0);
    if (errno != 0 || end == s || *end != '\0') {
        return -1;
    }
    *out = (uint64_t)val;
    return 0;
}

int main(int argc, char **argv) {
    const char *elf_path = NULL;
    const char *trace_path = NULL;
    const char *gdb_spec = NULL;
    const char *disk_path = NULL;
    const char *net_spec = NULL;
    const char *pcap_path = NULL;
    const char *qmp_spec = NULL;
    int gui_mode = 0;
    const char *cache_specs[4];
    int n_cache_specs = 0;
    const char *bp_spec = NULL;
    int perf_mode = 0;
    uint32_t sve_vl = 0;
    uint64_t mem_size = ONE_EMU_DEFAULT_MEM_SIZE;
    uint64_t max_insns = 0;
    int has_max_insns = 0;
    int semihosting = 0;
    int debug_mode = 0;
    int itrace = 0;
    int ftrace = 0;
    int user_mode = 0;
    int user_argc = 0;
    char **user_argv = NULL;

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (strcmp(arg, "--version") == 0) {
            printf("one-emu version %s\n", one_emu_version());
            return 0;
        } else if (strcmp(arg, "--user") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "one-emu: error: missing argument for --user\n");
                return 1;
            }
            user_mode = 1;
            elf_path = argv[i];
            user_argc = argc - i;
            user_argv = &argv[i];
            break;
        } else if (strcmp(arg, "--system") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "one-emu: error: missing argument for --system\n");
                return 1;
            }
            elf_path = argv[i];
        } else if (strcmp(arg, "--mem") == 0) {
            if (++i >= argc || parse_size(argv[i], &mem_size) != 0) {
                fprintf(stderr, "one-emu: error: invalid argument for --mem\n");
                return 1;
            }
        } else if (strcmp(arg, "--semihosting") == 0) {
            semihosting = 1;
        } else if (strcmp(arg, "--debug") == 0) {
            debug_mode = 1;
        } else if (strcmp(arg, "--itrace") == 0) {
            itrace = 1;
        } else if (strcmp(arg, "--ftrace") == 0) {
            ftrace = 1;
        } else if (strcmp(arg, "--gdb") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "one-emu: error: missing argument for --gdb\n");
                return 1;
            }
            gdb_spec = argv[i];
        } else if (strcmp(arg, "--disk") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "one-emu: error: missing argument for --disk\n");
                return 1;
            }
            disk_path = argv[i];
        } else if (strcmp(arg, "--net") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "one-emu: error: missing argument for --net\n");
                return 1;
            }
            net_spec = argv[i];
        } else if (strcmp(arg, "--pcap") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "one-emu: error: missing argument for --pcap\n");
                return 1;
            }
            pcap_path = argv[i];
        } else if (strcmp(arg, "--gui") == 0) {
            gui_mode = 1;
        } else if (strcmp(arg, "--headless") == 0) {
            gui_mode = 1;
        } else if (strcmp(arg, "--qmp") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "one-emu: error: missing argument for --qmp\n");
                return 1;
            }
            qmp_spec = argv[i];
            (void)qmp_spec;
        } else if (strcmp(arg, "--perf") == 0) {
            perf_mode = 1;
        } else if (strcmp(arg, "--cache") == 0) {
            if (++i >= argc || n_cache_specs >= 4) {
                fprintf(stderr, "one-emu: error: invalid argument for --cache\n");
                return 1;
            }
            cache_specs[n_cache_specs++] = argv[i];
        } else if (strcmp(arg, "--bp") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "one-emu: error: missing argument for --bp\n");
                return 1;
            }
            bp_spec = argv[i];
        } else if (strcmp(arg, "--sve-vl") == 0) {
            uint64_t v = 0;
            if (++i >= argc || parse_u64(argv[i], &v) != 0) {
                fprintf(stderr, "one-emu: error: invalid argument for --sve-vl\n");
                return 1;
            }
            sve_vl = (uint32_t)v;
        } else if (strcmp(arg, "--trace-commit") == 0) {
            if (++i >= argc) {
                fprintf(stderr, "one-emu: error: missing argument for --trace-commit\n");
                return 1;
            }
            trace_path = argv[i];
        } else if (strcmp(arg, "--max-insns") == 0) {
            if (++i >= argc || parse_u64(argv[i], &max_insns) != 0) {
                fprintf(stderr, "one-emu: error: invalid argument for --max-insns\n");
                return 1;
            }
            has_max_insns = 1;
        } else if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
            usage();
            return 0;
        } else {
            fprintf(stderr, "one-emu: error: unknown option '%s'\n", arg);
            usage();
            return 1;
        }
    }

    if (!elf_path) {
        fprintf(stderr, "one-emu: error: --system <elf> or --user <elf> is required\n");
        usage();
        return 1;
    }

    one_emu_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.mem_base = ONE_EMU_DEFAULT_MEM_BASE;
    cfg.mem_size = mem_size;
    cfg.sve_vl = sve_vl;
    cfg.flags = (semihosting ? ONE_EMU_F_SEMIHOSTING : 0) | (user_mode ? ONE_EMU_F_DEVICES_ONLY : 0);

    one_emu_t *emu = one_emu_create(&cfg);
    if (!emu) {
        return 1;
    }

    uint64_t entry = 0;
    if (user_mode) {
        uint64_t init_sp = 0;
        if (emu_user_init(emu, elf_path, user_argc, user_argv, &entry, &init_sp) != ONE_EMU_OK) {
            one_emu_destroy(emu);
            return 1;
        }
        one_emu_reset(emu, entry);
        emu->st.pstate = 0; /* EL0t, SPSel = 0 */
        emu->st.sp_el0 = init_sp;
        emu->cfg.flags &= ~ONE_EMU_F_DEVICES_ONLY;
    } else {
        if (one_emu_load_elf(emu, elf_path, &entry) != ONE_EMU_OK) {
            one_emu_destroy(emu);
            return 1;
        }
        if (disk_path && emu_dev_attach_disk(emu, disk_path) != 0) {
            fprintf(stderr, "one-emu: error: cannot attach disk '%s'\n", disk_path);
            one_emu_destroy(emu);
            return 1;
        }
        if (net_spec) {
            (void)emu_dev_attach_net(emu, net_spec, pcap_path);
        }
        if (gui_mode) {
            (void)emu_dev_enable_gui(emu, 1);
        }
        one_emu_reset(emu, entry);
    }

    FILE *trace_fp = NULL;
    int close_trace = 0;
    if (trace_path) {
        if (strcmp(trace_path, "-") == 0) {
            trace_fp = stdout;
        } else {
            trace_fp = fopen(trace_path, "w");
            if (!trace_fp) {
                fprintf(stderr, "one-emu: error: cannot open trace file '%s'\n", trace_path);
                one_emu_destroy(emu);
                return 1;
            }
            close_trace = 1;
        }
        emu_set_trace(emu, trace_fp);
    }

    emu_set_itrace(emu, itrace);
    emu_set_ftrace(emu, ftrace);
    if (perf_mode) {
        emu_perf_enable(emu);
    }
    for (int ci = 0; ci < n_cache_specs; ci++) {
        if (emu_perf_config_cache(emu, cache_specs[ci]) != 0) {
            fprintf(stderr, "one-emu: error: invalid --cache spec '%s'\n", cache_specs[ci]);
            one_emu_destroy(emu);
            return 1;
        }
    }
    if (bp_spec && emu_perf_config_bp(emu, bp_spec) != 0) {
        fprintf(stderr, "one-emu: error: invalid --bp spec '%s'\n", bp_spec);
        one_emu_destroy(emu);
        return 1;
    }
    if (ftrace || debug_mode) {
        emu_dbg_load_syms(emu, elf_path);
    }

    int exit_code = 0;
    if (gdb_spec) {
        exit_code = emu_gdb_serve(emu, gdb_spec);
    } else if (debug_mode) {
        exit_code = emu_dbg_repl(emu);
    } else {
        uint64_t executed = 0;
        for (;;) {
            if (has_max_insns && executed >= max_insns) {
                exit_code = 124;
                break;
            }
            uint64_t batch = 256ULL;
            if (has_max_insns && executed + batch > max_insns) {
                batch = max_insns - executed;
            }
            uint64_t before_insns = emu->insn_count;
            int rc = one_emu_step(emu, batch);
            executed += (emu->insn_count - before_insns);
            if (rc == ONE_EMU_HALTED) {
                exit_code = one_emu_exit_code(emu);
                break;
            }
            if (rc != ONE_EMU_OK) {
                exit_code = 1;
                break;
            }
            if (gui_mode && (executed & 0xFFFFULL) < batch) {
                int quit = 0;
                emu_dev_poll_gui(emu, &quit);
                if (quit) break;
            }
        }
    }

    if (trace_fp) {
        fflush(trace_fp);
        if (close_trace) {
            fclose(trace_fp);
        }
    }
    if (perf_mode) {
        emu_perf_report(emu, stderr);
    }
    emu_perf_free(emu);
    one_emu_destroy(emu);
    return exit_code;
}
