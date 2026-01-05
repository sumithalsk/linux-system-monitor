#pragma once

#include <stdbool.h>

#include "common.h"

bool read_cpu_times(cpu_times_t *out);

// Returns CPU busy percentage over the interval [prev, cur].
// Value is in [0, 100].
double cpu_usage_percent(const cpu_times_t *prev, const cpu_times_t *cur);

unsigned long long cpu_total_ticks(const cpu_times_t *t);
unsigned long long cpu_idle_ticks(const cpu_times_t *t);

