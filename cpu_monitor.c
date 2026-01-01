#include "cpu_monitor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Static variables for CPU state tracking */
static cpu_stat_t prev_stats = {0};
static unsigned long prev_total = 0;

/**
 * Parse a single line from /proc/stat
 * Format: cpu user nice system idle iowait irq softirq ...
 */
static int parse_cpu_stat_line(const char *line, cpu_stat_t *stats)
{
    if (!line || !stats) {
        return -1;
    }

    /* Parse CPU stats from /proc/stat format */
    int fields = sscanf(line, "cpu %lu %lu %lu %lu %lu %lu %lu",
                        &stats->user,
                        &stats->nice,
                        &stats->system,
                        &stats->idle,
                        &stats->iowait,
                        &stats->irq,
                        &stats->softirq);

    return (fields >= 4) ? 0 : -1;
}

/**
 * Calculate total CPU ticks
 */
static unsigned long calculate_total_ticks(const cpu_stat_t *stats)
{
    if (!stats) {
        return 0;
    }

    return stats->user + stats->nice + stats->system + stats->idle +
           stats->iowait + stats->irq + stats->softirq;
}

/**
 * Calculate work ticks (excluding idle time)
 */
static unsigned long calculate_work_ticks(const cpu_stat_t *stats)
{
    if (!stats) {
        return 0;
    }

    return stats->user + stats->nice + stats->system +
           stats->iowait + stats->irq + stats->softirq;
}

int cpu_monitor_init(void)
{
    /* Initialize by reading current CPU stats and seeding deltas */
    if (cpu_monitor_update(&prev_stats) != 0) {
        return -1;
    }
    prev_total = calculate_total_ticks(&prev_stats);
    return 0;
}

int cpu_monitor_update(cpu_stat_t *stats)
{
    FILE *fp = NULL;
    char line[256];
    int result = -1;

    if (!stats) {
        return -1;
    }

    fp = fopen(PROC_STAT_PATH, "r");
    if (!fp) {
        perror("Failed to open /proc/stat");
        return -1;
    }

    /* Read first line which contains aggregated CPU stats */
    if (fgets(line, sizeof(line), fp) != NULL) {
        result = parse_cpu_stat_line(line, stats);
    } else {
        perror("Failed to read from /proc/stat");
    }

    fclose(fp);
    return result;
}

float cpu_get_usage_percent(void)
{
    float usage_percent = 0.0f;
    if (cpu_monitor_sample(NULL, &usage_percent) != 0) {
        return -1.0f;
    }
    return usage_percent;
}

int cpu_monitor_sample(cpu_stat_t *out_stats, float *out_usage_percent)
{
    cpu_stat_t current_stats = {0};
    unsigned long current_total, current_work;
    unsigned long prev_work;
    unsigned long delta_total, delta_work;
    float usage_percent = 0.0f;

    if (cpu_monitor_update(&current_stats) != 0) {
        return -1;
    }

    current_total = calculate_total_ticks(&current_stats);
    current_work = calculate_work_ticks(&current_stats);
    prev_work = calculate_work_ticks(&prev_stats);

    delta_total = current_total - prev_total;
    delta_work = current_work - prev_work;

    if (delta_total > 0) {
        usage_percent = (float)delta_work / (float)delta_total * 100.0f;
        if (usage_percent < 0.0f) usage_percent = 0.0f;
        if (usage_percent > 100.0f) usage_percent = 100.0f;
    }

    prev_stats = current_stats;
    prev_total = current_total;

    if (out_stats) {
        *out_stats = current_stats;
    }
    if (out_usage_percent) {
        *out_usage_percent = usage_percent;
    }

    return 0;
}

void cpu_monitor_cleanup(void)
{
    /* Reset static variables */
    memset(&prev_stats, 0, sizeof(prev_stats));
    prev_total = 0;
}
