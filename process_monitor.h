#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "common.h"

typedef struct {
	int top_n;
	bool sort_by_cpu; // else sort by RSS
} proc_query_t;

// Collect a snapshot of processes, computing per-process CPU% using previous sample state.
// The returned array is owned by the caller (free with free()).
proc_info_t *collect_process_snapshot(
	const proc_query_t *query,
	unsigned long long total_cpu_ticks_delta,
	double interval_s,
	size_t *out_count
);

// Collect thread snapshot for a given pid. Requires total CPU ticks delta.
// Returned array is owned by caller (free with free()).
thread_info_t *collect_thread_snapshot(
	int pid,
	int top_n,
	unsigned long long total_cpu_ticks_delta,
	size_t *out_count
);

