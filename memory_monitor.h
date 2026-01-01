#ifndef MEMORY_MONITOR_H
#define MEMORY_MONITOR_H

#include "common.h"

/**
 * Initialize memory monitoring
 * Returns 0 on success, -1 on failure
 */
int memory_monitor_init(void);

/**
 * Update memory statistics from /proc/meminfo
 * Returns 0 on success, -1 on failure
 */
int memory_monitor_update(memory_stat_t *stats);

/**
 * Get memory usage percentage
 * Returns percentage (0-100), or -1 on error
 */
float memory_get_usage_percent(void);

/**
 * Get swap usage percentage
 * Returns percentage (0-100), or -1 on error
 */
float memory_get_swap_percent(void);

/**
 * Format bytes to human-readable string (e.g., "512 MB")
 * buffer must be at least 32 bytes
 */
void memory_format_bytes(unsigned long bytes, char *buffer, int size);

/**
 * Cleanup memory monitoring resources
 */
void memory_monitor_cleanup(void);

#endif /* MEMORY_MONITOR_H */
