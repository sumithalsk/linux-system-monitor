#ifndef CPU_MONITOR_H
#define CPU_MONITOR_H

#include "common.h"

/**
 * Initialize CPU monitoring - reads initial CPU stats
 * Returns 0 on success, -1 on failure
 */
int cpu_monitor_init(void);

/**
 * Update CPU statistics from /proc/stat
 * Calculates CPU usage percentages
 * Returns 0 on success, -1 on failure
 */
int cpu_monitor_update(cpu_stat_t *stats);

/**
 * Sample CPU stats and compute usage percent in one operation.
 * If out_stats is non-NULL, receives the sampled /proc/stat values.
 * If out_usage_percent is non-NULL, receives computed CPU usage (0-100).
 * Returns 0 on success, -1 on failure.
 */
int cpu_monitor_sample(cpu_stat_t *out_stats, float *out_usage_percent);

/**
 * Get CPU usage percentage since last update
 * Returns percentage (0-100), or -1 on error
 */
float cpu_get_usage_percent(void);

/**
 * Cleanup CPU monitoring resources
 */
void cpu_monitor_cleanup(void);

#endif /* CPU_MONITOR_H */
