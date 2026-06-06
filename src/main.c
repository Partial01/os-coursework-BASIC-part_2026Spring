#include "oslab.h"

#include <stdio.h>
#include <string.h>

static void usage(const char *prog)
{
    fprintf(stderr, "Usage:\n");
    fprintf(stderr, "  %s sched <input>\n", prog);
    fprintf(stderr, "  %s partition <input>\n", prog);
    fprintf(stderr, "  %s page <input>\n", prog);
    fprintf(stderr, "  %s sync_pc\n", prog);
    fprintf(stderr, "  %s sync_rw\n", prog);
    fprintf(stderr, "  %s fs <script>\n", prog);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        usage(argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "sched") == 0) {
        if (argc != 3) {
            usage(argv[0]);
            return 1;
        }
        return run_scheduler(argv[2]);
    }
    if (strcmp(argv[1], "partition") == 0) {
        if (argc != 3) {
            usage(argv[0]);
            return 1;
        }
        return run_partition(argv[2]);
    }
    if (strcmp(argv[1], "page") == 0) {
        if (argc != 3) {
            usage(argv[0]);
            return 1;
        }
        return run_page(argv[2]);
    }
    if (strcmp(argv[1], "sync_pc") == 0) {
        return run_sync_pc();
    }
    if (strcmp(argv[1], "sync_rw") == 0) {
        return run_sync_rw();
    }
    if (strcmp(argv[1], "fs") == 0) {
        if (argc != 3) {
            usage(argv[0]);
            return 1;
        }
        return run_fs(argv[2]);
    }

    fprintf(stderr, "Unknown module: %s\n", argv[1]);
    usage(argv[0]);
    return 1;
}
