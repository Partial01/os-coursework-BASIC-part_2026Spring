#include "oslab.h"

#include <stdio.h>
#include <string.h>

#define MAX_FRAMES 32
#define MAX_REFS 512

static void print_frames(const int *frames, int frame_count)
{
    int i;
    printf("[");
    for (i = 0; i < frame_count; i++) {
        if (frames[i] < 0) {
            printf(" -");
        } else {
            printf(" %d", frames[i]);
        }
    }
    printf(" ]");
}

static int find_page(const int *frames, int frame_count, int page)
{
    int i;
    for (i = 0; i < frame_count; i++) {
        if (frames[i] == page) {
            return i;
        }
    }
    return -1;
}

static void simulate_fifo(const int *refs, int ref_count, int frame_count)
{
    int frames[MAX_FRAMES];
    int replace = 0;
    int faults = 0;
    int i;

    for (i = 0; i < frame_count; i++) {
        frames[i] = -1;
    }

    printf("\n=== FIFO Page Replacement ===\n");
    printf("%-6s %-8s %-20s %-6s\n", "Step", "Page", "Frames", "Result");
    for (i = 0; i < ref_count; i++) {
        int hit = find_page(frames, frame_count, refs[i]) >= 0;
        if (!hit) {
            faults++;
            frames[replace] = refs[i];
            replace = (replace + 1) % frame_count;
        }
        printf("%-6d %-8d ", i + 1, refs[i]);
        print_frames(frames, frame_count);
        printf(" %-6s\n", hit ? "Hit" : "Miss");
    }
    printf("Page faults: %d / %d, fault rate: %.2f%%\n",
           faults, ref_count, 100.0 * faults / ref_count);
}

static void simulate_lru(const int *refs, int ref_count, int frame_count)
{
    int frames[MAX_FRAMES];
    int last_used[MAX_FRAMES];
    int faults = 0;
    int i;

    for (i = 0; i < frame_count; i++) {
        frames[i] = -1;
        last_used[i] = -1;
    }

    printf("\n=== LRU Page Replacement ===\n");
    printf("%-6s %-8s %-20s %-6s\n", "Step", "Page", "Frames", "Result");
    for (i = 0; i < ref_count; i++) {
        int pos = find_page(frames, frame_count, refs[i]);
        int hit = pos >= 0;
        if (hit) {
            last_used[pos] = i;
        } else {
            int victim = -1;
            int j;
            faults++;
            for (j = 0; j < frame_count; j++) {
                if (frames[j] < 0) {
                    victim = j;
                    break;
                }
            }
            if (victim < 0) {
                victim = 0;
                for (j = 1; j < frame_count; j++) {
                    if (last_used[j] < last_used[victim]) {
                        victim = j;
                    }
                }
            }
            frames[victim] = refs[i];
            last_used[victim] = i;
        }
        printf("%-6d %-8d ", i + 1, refs[i]);
        print_frames(frames, frame_count);
        printf(" %-6s\n", hit ? "Hit" : "Miss");
    }
    printf("Page faults: %d / %d, fault rate: %.2f%%\n",
           faults, ref_count, 100.0 * faults / ref_count);
}

int run_page(const char *path)
{
    FILE *fp = fopen(path, "r");
    char line[MAX_LINE_LEN];
    int frames = -1;
    int refs[MAX_REFS];
    int ref_count = 0;
    int line_no = 0;

    if (fp == NULL) {
        perror(path);
        return 1;
    }

    while (fgets(line, sizeof(line), fp) != NULL) {
        char *s;
        line_no++;
        strip_comment(line);
        s = trim(line);
        if (*s == '\0') {
            continue;
        }
        if (strncmp(s, "FRAMES", 6) == 0) {
            if (sscanf(s, "FRAMES %d", &frames) != 1 || frames <= 0 || frames > MAX_FRAMES) {
                fprintf(stderr, "%s:%d: invalid FRAMES value\n", path, line_no);
                fclose(fp);
                return 1;
            }
        } else if (strncmp(s, "REFERENCE", 9) == 0) {
            char *p = s + 9;
            int value;
            int used;
            while (sscanf(p, "%d%n", &value, &used) == 1) {
                if (ref_count >= MAX_REFS) {
                    fprintf(stderr, "Too many page references, max is %d\n", MAX_REFS);
                    fclose(fp);
                    return 1;
                }
                refs[ref_count++] = value;
                p += used;
            }
        } else {
            fprintf(stderr, "%s:%d: unknown command\n", path, line_no);
            fclose(fp);
            return 1;
        }
    }
    fclose(fp);

    if (frames <= 0 || ref_count == 0) {
        fprintf(stderr, "Input must contain FRAMES and REFERENCE lines\n");
        return 1;
    }

    printf("Frames: %d, references: %d\n", frames, ref_count);
    simulate_fifo(refs, ref_count, frames);
    simulate_lru(refs, ref_count, frames);
    return 0;
}
