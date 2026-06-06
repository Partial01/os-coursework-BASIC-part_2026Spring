#include "oslab.h"

#include <ctype.h>
#include <string.h>

char *trim(char *s)
{
    char *end;

    while (isspace((unsigned char)*s)) {
        s++;
    }
    if (*s == '\0') {
        return s;
    }

    end = s + strlen(s) - 1;
    while (end > s && isspace((unsigned char)*end)) {
        *end = '\0';
        end--;
    }
    return s;
}

void strip_comment(char *s)
{
    char *p = strchr(s, '#');
    if (p != NULL) {
        *p = '\0';
    }
}

int is_blank_or_comment(const char *s)
{
    while (isspace((unsigned char)*s)) {
        s++;
    }
    return *s == '\0' || *s == '#';
}
