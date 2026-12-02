#pragma once
#include <stdio.h>
#include <string.h>

// True once a library whose path contains `name` is mapped into this process.
static inline bool isLibraryLoaded(const char *name) {
    FILE *fp = fopen("/proc/self/maps", "r");
    if (!fp) return false;
    char line[512];
    bool found = false;
    while (fgets(line, sizeof(line), fp)) {
        if (strstr(line, name)) { found = true; break; }
    }
    fclose(fp);
    return found;
}
