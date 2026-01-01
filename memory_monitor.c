#include "memory_monitor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned long total_swap = 0;

int memory_monitor_init(void)
{
    /* Initialize swap memory info */
    memory_stat_t stats = {0};
    if (memory_monitor_update(&stats) != 0) {
        return -1;
    }
    total_swap = 0; /* Will be updated on first actual call */
    return 0;
}

int memory_monitor_update(memory_stat_t *stats)
{
    FILE *fp = NULL;
    char line[256];
    char key[64];
    unsigned long value;
    unsigned long swap_total = 0, swap_free = 0;

    if (!stats) {
        return -1;
    }

    /* Initialize to zero */
    memset(stats, 0, sizeof(memory_stat_t));

    fp = fopen(PROC_MEMINFO_PATH, "r");
    if (!fp) {
        perror("Failed to open /proc/meminfo");
        return -1;
    }

    /* Parse /proc/meminfo */
    while (fgets(line, sizeof(line), fp) != NULL) {
        /* Format: KeyName:    value kB */
        if (sscanf(line, "%63[^:]: %lu", key, &value) == 2) {
            if (strcmp(key, "MemTotal") == 0) {
                stats->total_mem = value;
            } else if (strcmp(key, "MemAvailable") == 0) {
                stats->available_mem = value;
            } else if (strcmp(key, "MemFree") == 0) {
                stats->free_mem = value;
            } else if (strcmp(key, "Cached") == 0) {
                stats->cached = value;
            } else if (strcmp(key, "Buffers") == 0) {
                stats->buffers = value;
            } else if (strcmp(key, "SwapTotal") == 0) {
                swap_total = value;
                total_swap = value;
            } else if (strcmp(key, "SwapFree") == 0) {
                swap_free = value;
            }
        }
    }

    fclose(fp);
    return 0;
}

float memory_get_usage_percent(void)
{
    memory_stat_t stats = {0};
    float usage_percent = 0.0;

    if (memory_monitor_update(&stats) != 0) {
        return -1.0;
    }

    if (stats.total_mem > 0) {
        unsigned long used_mem = stats.total_mem - stats.available_mem;
        usage_percent = (float)used_mem / stats.total_mem * 100.0;
        if (usage_percent > 100.0) {
            usage_percent = 100.0;
        }
    }

    return usage_percent;
}

float memory_get_swap_percent(void)
{
    memory_stat_t stats = {0};
    float swap_percent = 0.0;

    if (memory_monitor_update(&stats) != 0) {
        return -1.0;
    }

    if (total_swap > 0) {
        unsigned long swap_free = 0;
        FILE *fp = fopen(PROC_MEMINFO_PATH, "r");
        
        if (fp) {
            char line[256];
            while (fgets(line, sizeof(line), fp) != NULL) {
                char key[64];
                unsigned long value;
                if (sscanf(line, "%63[^:]: %lu", key, &value) == 2) {
                    if (strcmp(key, "SwapFree") == 0) {
                        swap_free = value;
                        break;
                    }
                }
            }
            fclose(fp);

            unsigned long swap_used = total_swap - swap_free;
            swap_percent = (float)swap_used / total_swap * 100.0;
            if (swap_percent > 100.0) {
                swap_percent = 100.0;
            }
        }
    }

    return swap_percent;
}

void memory_format_bytes(unsigned long bytes, char *buffer, int size)
{
    const char *units[] = {"B", "KB", "MB", "GB", "TB"};
    double value = (double)bytes;
    int unit_idx = 0;

    if (!buffer || size < 16) {
        return;
    }

    /* Convert to appropriate unit */
    while (value >= 1024.0 && unit_idx < 4) {
        value /= 1024.0;
        unit_idx++;
    }

    snprintf(buffer, size, "%.2f %s", value, units[unit_idx]);
}

void memory_monitor_cleanup(void)
{
    total_swap = 0;
}
