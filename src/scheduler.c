#include "oslab.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SEGMENTS 512

typedef struct {
    char pid[MAX_PID_LEN];
    int arrival;
    int burst;
    int priority;
    int index;
    int remaining;
    int start;
    int finish;
    int started;
    int done;
} Process;

typedef struct {
    char label[MAX_PID_LEN];
    int start;
    int end;
} Segment;

static void add_segment(Segment *segments, int *count, const char *label, int start, int end)
{
    if (start == end) {
        return;
    }
    if (*count > 0 && strcmp(segments[*count - 1].label, label) == 0 &&
        segments[*count - 1].end == start) {
        segments[*count - 1].end = end;
        return;
    }
    if (*count >= MAX_SEGMENTS) {
        fprintf(stderr, "Too many Gantt segments; truncating output.\n");
        return;
    }
    snprintf(segments[*count].label, sizeof(segments[*count].label), "%s", label);
    segments[*count].start = start;
    segments[*count].end = end;
    (*count)++;
}

static int cmp_arrival_index(const void *a, const void *b, void *ctx)
{
    const Process *p = (const Process *)ctx;
    int ia = *(const int *)a;
    int ib = *(const int *)b;

    if (p[ia].arrival != p[ib].arrival) {
        return p[ia].arrival - p[ib].arrival;
    }
    return p[ia].index - p[ib].index;
}

static void sort_indices_by_arrival(Process *p, int n, int *order)
{
    int i;
    for (i = 0; i < n; i++) {
        order[i] = i;
    }

    /* Portable insertion sort keeps the code independent of qsort_r variants. */
    for (i = 1; i < n; i++) {
        int key = order[i];
        int j = i - 1;
        while (j >= 0 && cmp_arrival_index(&key, &order[j], p) < 0) {
            order[j + 1] = order[j];
            j--;
        }
        order[j + 1] = key;
    }
}

static void reset_processes(Process *dst, const Process *src, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        dst[i] = src[i];
        dst[i].remaining = src[i].burst;
        dst[i].start = -1;
        dst[i].finish = -1;
        dst[i].started = 0;
        dst[i].done = 0;
    }
}

static void print_result(const char *name, Process *p, int n, Segment *segments, int seg_count)
{
    double total_tat = 0.0;
    double total_wait = 0.0;
    double total_resp = 0.0;
    int i;

    printf("\n=== %s ===\n", name);
    printf("Gantt Chart:\n");
    for (i = 0; i < seg_count; i++) {
        printf("[%d-%d: %s]%s", segments[i].start, segments[i].end, segments[i].label,
               i + 1 == seg_count ? "\n" : " ");
    }

    printf("\n%-8s %7s %6s %8s %7s %7s %11s %8s %9s\n",
           "PID", "Arrive", "Burst", "Priority", "Start", "Finish", "Turnaround",
           "Waiting", "Response");
    for (i = 0; i < n; i++) {
        int turnaround = p[i].finish - p[i].arrival;
        int waiting = turnaround - p[i].burst;
        int response = p[i].start - p[i].arrival;
        total_tat += turnaround;
        total_wait += waiting;
        total_resp += response;
        printf("%-8s %7d %6d %8d %7d %7d %11d %8d %9d\n",
               p[i].pid, p[i].arrival, p[i].burst, p[i].priority, p[i].start,
               p[i].finish, turnaround, waiting, response);
    }

    printf("Average turnaround: %.2f, waiting: %.2f, response: %.2f\n",
           total_tat / n, total_wait / n, total_resp / n);
}

static void run_fcfs(const Process *base, int n)
{
    Process p[MAX_PROCESSES];
    Segment segments[MAX_SEGMENTS];
    int seg_count = 0;
    int order[MAX_PROCESSES];
    int time = 0;
    int k;

    reset_processes(p, base, n);
    sort_indices_by_arrival(p, n, order);

    for (k = 0; k < n; k++) {
        int i = order[k];
        if (time < p[i].arrival) {
            add_segment(segments, &seg_count, "IDLE", time, p[i].arrival);
            time = p[i].arrival;
        }
        p[i].start = time;
        add_segment(segments, &seg_count, p[i].pid, time, time + p[i].burst);
        time += p[i].burst;
        p[i].finish = time;
    }

    print_result("FCFS", p, n, segments, seg_count);
}

static int next_undone_arrival(Process *p, int n)
{
    int i;
    int best = -1;
    for (i = 0; i < n; i++) {
        if (!p[i].done && (best < 0 || p[i].arrival < best)) {
            best = p[i].arrival;
        }
    }
    return best;
}

static void run_sjf(const Process *base, int n)
{
    Process p[MAX_PROCESSES];
    Segment segments[MAX_SEGMENTS];
    int seg_count = 0;
    int time = 0;
    int done = 0;

    reset_processes(p, base, n);
    while (done < n) {
        int i;
        int pick = -1;
        for (i = 0; i < n; i++) {
            if (p[i].done || p[i].arrival > time) {
                continue;
            }
            if (pick < 0 || p[i].burst < p[pick].burst ||
                (p[i].burst == p[pick].burst && p[i].arrival < p[pick].arrival) ||
                (p[i].burst == p[pick].burst && p[i].arrival == p[pick].arrival &&
                 p[i].index < p[pick].index)) {
                pick = i;
            }
        }
        if (pick < 0) {
            int next = next_undone_arrival(p, n);
            add_segment(segments, &seg_count, "IDLE", time, next);
            time = next;
            continue;
        }
        p[pick].start = time;
        add_segment(segments, &seg_count, p[pick].pid, time, time + p[pick].burst);
        time += p[pick].burst;
        p[pick].finish = time;
        p[pick].done = 1;
        done++;
    }

    print_result("SJF (non-preemptive)", p, n, segments, seg_count);
}

static void run_priority(const Process *base, int n)
{
    Process p[MAX_PROCESSES];
    Segment segments[MAX_SEGMENTS];
    int seg_count = 0;
    int time = 0;
    int done = 0;

    reset_processes(p, base, n);
    while (done < n) {
        int i;
        int pick = -1;
        for (i = 0; i < n; i++) {
            if (p[i].done || p[i].arrival > time) {
                continue;
            }
            if (pick < 0 || p[i].priority < p[pick].priority ||
                (p[i].priority == p[pick].priority && p[i].arrival < p[pick].arrival) ||
                (p[i].priority == p[pick].priority && p[i].arrival == p[pick].arrival &&
                 p[i].index < p[pick].index)) {
                pick = i;
            }
        }
        if (pick < 0) {
            int next = next_undone_arrival(p, n);
            add_segment(segments, &seg_count, "IDLE", time, next);
            time = next;
            continue;
        }
        p[pick].start = time;
        add_segment(segments, &seg_count, p[pick].pid, time, time + p[pick].burst);
        time += p[pick].burst;
        p[pick].finish = time;
        p[pick].done = 1;
        done++;
    }

    print_result("Priority (non-preemptive, smaller number is higher)", p, n, segments, seg_count);
}

static void run_rr(const Process *base, int n, int quantum)
{
    Process p[MAX_PROCESSES];
    Segment segments[MAX_SEGMENTS];
    int seg_count = 0;
    int order[MAX_PROCESSES];
    int queue[MAX_SEGMENTS];
    int head = 0;
    int tail = 0;
    int next_arrival = 0;
    int time = 0;
    int done = 0;

    reset_processes(p, base, n);
    sort_indices_by_arrival(p, n, order);

    if (quantum <= 0) {
        quantum = 1;
    }

    while (done < n) {
        while (next_arrival < n && p[order[next_arrival]].arrival <= time) {
            queue[tail++ % MAX_SEGMENTS] = order[next_arrival++];
        }

        if (head == tail) {
            int next_time = p[order[next_arrival]].arrival;
            add_segment(segments, &seg_count, "IDLE", time, next_time);
            time = next_time;
            continue;
        }

        {
            int i = queue[head++ % MAX_SEGMENTS];
            int run = p[i].remaining < quantum ? p[i].remaining : quantum;
            if (!p[i].started) {
                p[i].start = time;
                p[i].started = 1;
            }
            add_segment(segments, &seg_count, p[i].pid, time, time + run);
            time += run;
            p[i].remaining -= run;

            while (next_arrival < n && p[order[next_arrival]].arrival <= time) {
                queue[tail++ % MAX_SEGMENTS] = order[next_arrival++];
            }

            if (p[i].remaining > 0) {
                queue[tail++ % MAX_SEGMENTS] = i;
            } else {
                p[i].finish = time;
                p[i].done = 1;
                done++;
            }
        }
    }

    print_result("Round Robin", p, n, segments, seg_count);
}

int run_scheduler(const char *path)
{
    FILE *fp = fopen(path, "r");
    Process processes[MAX_PROCESSES];
    char line[MAX_LINE_LEN];
    int n = 0;
    int quantum = 2;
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

        if (strncmp(s, "QUANTUM", 7) == 0) {
            if (sscanf(s, "QUANTUM %d", &quantum) != 1 || quantum <= 0) {
                fprintf(stderr, "%s:%d: invalid QUANTUM line\n", path, line_no);
                fclose(fp);
                return 1;
            }
            continue;
        }

        if (n >= MAX_PROCESSES) {
            fprintf(stderr, "Too many processes, max is %d\n", MAX_PROCESSES);
            fclose(fp);
            return 1;
        }
        if (sscanf(s, "%31s %d %d %d", processes[n].pid, &processes[n].arrival,
                   &processes[n].burst, &processes[n].priority) != 4 ||
            processes[n].arrival < 0 || processes[n].burst <= 0) {
            fprintf(stderr, "%s:%d: expected '<pid> <arrival> <burst> <priority>'\n",
                    path, line_no);
            fclose(fp);
            return 1;
        }
        processes[n].index = n;
        n++;
    }
    fclose(fp);

    if (n == 0) {
        fprintf(stderr, "No process records found in %s\n", path);
        return 1;
    }

    printf("Loaded %d processes, RR quantum = %d\n", n, quantum);
    run_fcfs(processes, n);
    run_sjf(processes, n);
    run_rr(processes, n, quantum);
    run_priority(processes, n);
    return 0;
}
