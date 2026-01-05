#include "memory_monitor.h"

#include <stdio.h>
#include <string.h>

static void set_if_match(const char *key, const char *want, long value, long *out) {
	if (*out >= 0) {
		return;
	}
	if (strcmp(key, want) == 0) {
		*out = value;
	}
}

bool read_mem_info(mem_info_t *out) {
	if (!out) {
		return false;
	}

	// Init as -1 so we can detect missing fields
	out->mem_total_kb = -1;
	out->mem_available_kb = -1;
	out->mem_free_kb = -1;
	out->buffers_kb = -1;
	out->cached_kb = -1;

	FILE *f = fopen("/proc/meminfo", "r");
	if (!f) {
		return false;
	}

	char key[64];
	long value = 0;
	char unit[32];

	// Example: MemTotal:       16321532 kB
	while (fscanf(f, "%63[^:]: %ld %31s\n", key, &value, unit) == 3) {
		set_if_match(key, "MemTotal", value, &out->mem_total_kb);
		set_if_match(key, "MemAvailable", value, &out->mem_available_kb);
		set_if_match(key, "MemFree", value, &out->mem_free_kb);
		set_if_match(key, "Buffers", value, &out->buffers_kb);
		set_if_match(key, "Cached", value, &out->cached_kb);
	}

	fclose(f);

	return out->mem_total_kb > 0 && out->mem_available_kb > 0;
}

