#ifndef PROCESS_MONITOR_H
#define PROCESS_MONITOR_H

#include "common.h"

/**
 * Initialize process monitoring
 * Returns 0 on success, -1 on failure
 */
int process_monitor_init(void);

/**
 * Scan /proc directory and collect active processes
 * Allocates memory for process list (caller must free)
 * Returns number of processes found, -1 on error
 */
int process_monitor_scan(process_info_t **processes, int max_count);

/**
 * Get top N processes by memory usage
 * Returns 0 on success, -1 on failure
 */
int process_get_top_by_memory(process_info_t *processes, int count,
                               process_info_t *top_processes, int top_n);

/**
 * Get top N processes by CPU usage
 * Returns 0 on success, -1 on failure
 */
int process_get_top_by_cpu(process_info_t *processes, int count,
                            process_info_t *top_processes, int top_n);

/**
 * Cleanup process monitoring resources
 */
void process_monitor_cleanup(void);

#endif /* PROCESS_MONITOR_H */
