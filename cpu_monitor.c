#include "cpu_monitor.h"

#include <stdio.h>

bool read_cpu_times(cpu_times_t *out) {
	if (!out) {
		return false;
	}

	FILE *f = fopen("/proc/stat", "r");
	if (!f) {
		return false;
	}

	// cpu  user nice system idle iowait irq softirq steal ...
	char tag[16] = {0};
	int rc = fscanf(
		f,
		"%15s %llu %llu %llu %llu %llu %llu %llu %llu",
		tag,
		&out->user,
		&out->nice,
		&out->system,
		&out->idle,
		&out->iowait,
		&out->irq,
		&out->softirq,
		&out->steal
	);

	fclose(f);
	return rc >= 5; // minimum fields exist
}

unsigned long long cpu_total_ticks(const cpu_times_t *t) {
	return t->user + t->nice + t->system + t->idle + t->iowait + t->irq + t->softirq + t->steal;
}

unsigned long long cpu_idle_ticks(const cpu_times_t *t) {
	return t->idle + t->iowait;
}

double cpu_usage_percent(const cpu_times_t *prev, const cpu_times_t *cur) {
	unsigned long long prev_total = cpu_total_ticks(prev);
	unsigned long long cur_total = cpu_total_ticks(cur);
	unsigned long long prev_idle = cpu_idle_ticks(prev);
	unsigned long long cur_idle = cpu_idle_ticks(cur);

	unsigned long long total_delta = (cur_total >= prev_total) ? (cur_total - prev_total) : 0ULL;
	unsigned long long idle_delta = (cur_idle >= prev_idle) ? (cur_idle - prev_idle) : 0ULL;

	if (total_delta == 0ULL) {
		return 0.0;
	}

	double busy = (double)(total_delta - idle_delta);
	double pct = (busy / (double)total_delta) * 100.0;
	if (pct < 0.0) pct = 0.0;
	if (pct > 100.0) pct = 100.0;
	return pct;
}

