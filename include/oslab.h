#ifndef OSLAB_H
#define OSLAB_H

#include <stddef.h>

#define MAX_PROCESSES 64
#define MAX_PID_LEN 32
#define MAX_LINE_LEN 512

char *trim(char *s);
int is_blank_or_comment(const char *s);
void strip_comment(char *s);

int run_scheduler(const char *path);
int run_partition(const char *path);
int run_page(const char *path);
int run_sync_pc(void);
int run_sync_rw(void);
int run_fs(const char *path);

#endif
