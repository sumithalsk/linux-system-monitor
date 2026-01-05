// Common types and helpers for the Linux System Monitor.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
	unsigned long long user;
	unsigned long long nice;
	unsigned long long system;
	unsigned long long idle;
	unsigned long long iowait;
	unsigned long long irq;
	unsigned long long softirq;
	unsigned long long steal;
} cpu_times_t;

typedef struct {
	long mem_total_kb;
	long mem_available_kb;
	long mem_free_kb;
	long buffers_kb;
	long cached_kb;
} mem_info_t;

typedef struct {
	int pid;
	char comm[256];
	char state;
	long threads;
	unsigned long long proc_time_ticks; // utime+stime
	long rss_kb;
	double cpu_pct;
} proc_info_t;

typedef struct {
	int tid;
	char comm[256];
	char state;
	unsigned long long time_ticks; // utime+stime
	double cpu_pct;
} thread_info_t;

