#include "oslab.h"

#include <stdio.h>
#include <string.h>

#define MAX_PARTITIONS 256
#define MAX_OPS 256

typedef enum {
    OP_ALLOC,
    OP_FREE
} OpType;

typedef struct {
    OpType type;
    char pid[MAX_PID_LEN];
    int size;
} MemOp;

typedef struct {
    int start;
    int size;
    int free;
    char pid[MAX_PID_LEN];
} Partition;

static void print_table(const Partition *parts, int count)
{
    int i;
    printf("%-8s %-8s %-8s %-12s\n", "Start", "Size", "Status", "PID");
    for (i = 0; i < count; i++) {
        printf("%-8d %-8d %-8s %-12s\n", parts[i].start, parts[i].size,
               parts[i].free ? "Free" : "Used", parts[i].free ? "-" : parts[i].pid);
    }
}

static void merge_free(Partition *parts, int *count)
{
    int i = 0;
    while (i + 1 < *count) {
        if (parts[i].free && parts[i + 1].free) {
            int j;
            parts[i].size += parts[i + 1].size;
            for (j = i + 1; j + 1 < *count; j++) {
                parts[j] = parts[j + 1];
            }
            (*count)--;
        } else {
            i++;
        }
    }
}

static int pid_exists(const Partition *parts, int count, const char *pid)
{
    int i;
    for (i = 0; i < count; i++) {
        if (!parts[i].free && strcmp(parts[i].pid, pid) == 0) {
            return 1;
        }
    }
    return 0;
}

static void do_alloc(Partition *parts, int *count, const char *pid, int size, int best_fit)
{
    int i;
    int pick = -1;

    if (pid_exists(parts, *count, pid)) {
        printf("ALLOC %s %d -> failed: pid already exists\n", pid, size);
        return;
    }

    for (i = 0; i < *count; i++) {
        if (!parts[i].free || parts[i].size < size) {
            continue;
        }
        if (!best_fit) {
            pick = i;
            break;
        }
        if (pick < 0 || parts[i].size < parts[pick].size) {
            pick = i;
        }
    }

    if (pick < 0) {
        printf("ALLOC %s %d -> failed: no block large enough\n", pid, size);
        return;
    }

    if (parts[pick].size == size) {
        parts[pick].free = 0;
        snprintf(parts[pick].pid, sizeof(parts[pick].pid), "%s", pid);
    } else {
        int j;
        if (*count >= MAX_PARTITIONS) {
            printf("ALLOC %s %d -> failed: partition table full\n", pid, size);
            return;
        }
        for (j = *count; j > pick + 1; j--) {
            parts[j] = parts[j - 1];
        }
        parts[pick + 1].start = parts[pick].start + size;
        parts[pick + 1].size = parts[pick].size - size;
        parts[pick + 1].free = 1;
        parts[pick + 1].pid[0] = '\0';

        parts[pick].size = size;
        parts[pick].free = 0;
        snprintf(parts[pick].pid, sizeof(parts[pick].pid), "%s", pid);
        (*count)++;
    }
    printf("ALLOC %s %d -> ok\n", pid, size);
}

static void do_free(Partition *parts, int *count, const char *pid)
{
    int i;
    for (i = 0; i < *count; i++) {
        if (!parts[i].free && strcmp(parts[i].pid, pid) == 0) {
            parts[i].free = 1;
            parts[i].pid[0] = '\0';
            merge_free(parts, count);
            printf("FREE %s -> ok\n", pid);
            return;
        }
    }
    printf("FREE %s -> failed: pid not found\n", pid);
}

static void simulate(const char *name, int memory_size, const MemOp *ops, int op_count, int best_fit)
{
    Partition parts[MAX_PARTITIONS];
    int count = 1;
    int i;

    parts[0].start = 0;
    parts[0].size = memory_size;
    parts[0].free = 1;
    parts[0].pid[0] = '\0';

    printf("\n=== %s ===\n", name);
    printf("Initial memory size: %d\n", memory_size);
    print_table(parts, count);

    for (i = 0; i < op_count; i++) {
        printf("\nStep %d: ", i + 1);
        if (ops[i].type == OP_ALLOC) {
            do_alloc(parts, &count, ops[i].pid, ops[i].size, best_fit);
        } else {
            do_free(parts, &count, ops[i].pid);
        }
        print_table(parts, count);
    }
}

int run_partition(const char *path)
{
    FILE *fp = fopen(path, "r");
    char line[MAX_LINE_LEN];
    MemOp ops[MAX_OPS];
    int memory_size = -1;
    int op_count = 0;
    int line_no = 0;

    if (fp == NULL) {
        perror(path);
        return 1;
    }

    while (fgets(line, sizeof(line), fp) != NULL) {
        char cmd[32];
        char pid[MAX_PID_LEN];
        int size;
        char *s;

        line_no++;
        strip_comment(line);
        s = trim(line);
        if (*s == '\0') {
            continue;
        }

        if (sscanf(s, "%31s", cmd) != 1) {
            continue;
        }
        if (strcmp(cmd, "MEMORY") == 0) {
            if (sscanf(s, "MEMORY %d", &memory_size) != 1 || memory_size <= 0) {
                fprintf(stderr, "%s:%d: invalid MEMORY line\n", path, line_no);
                fclose(fp);
                return 1;
            }
        } else if (strcmp(cmd, "ALLOC") == 0) {
            if (op_count >= MAX_OPS ||
                sscanf(s, "ALLOC %31s %d", pid, &size) != 2 || size <= 0) {
                fprintf(stderr, "%s:%d: invalid ALLOC line\n", path, line_no);
                fclose(fp);
                return 1;
            }
            ops[op_count].type = OP_ALLOC;
            snprintf(ops[op_count].pid, sizeof(ops[op_count].pid), "%s", pid);
            ops[op_count].size = size;
            op_count++;
        } else if (strcmp(cmd, "FREE") == 0) {
            if (op_count >= MAX_OPS || sscanf(s, "FREE %31s", pid) != 1) {
                fprintf(stderr, "%s:%d: invalid FREE line\n", path, line_no);
                fclose(fp);
                return 1;
            }
            ops[op_count].type = OP_FREE;
            snprintf(ops[op_count].pid, sizeof(ops[op_count].pid), "%s", pid);
            ops[op_count].size = 0;
            op_count++;
        } else {
            fprintf(stderr, "%s:%d: unknown command '%s'\n", path, line_no, cmd);
            fclose(fp);
            return 1;
        }
    }
    fclose(fp);

    if (memory_size <= 0) {
        fprintf(stderr, "Missing MEMORY line in %s\n", path);
        return 1;
    }

    simulate("First Fit", memory_size, ops, op_count, 0);
    simulate("Best Fit", memory_size, ops, op_count, 1);
    return 0;
}
