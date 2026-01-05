#include "process_monitor.h"

#include "utils.h"

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysinfo.h>
#include <unistd.h>

typedef struct {
	int id;
	unsigned long long time_ticks;
} prev_time_entry_t;

static prev_time_entry_t *g_prev_procs = NULL;
static size_t g_prev_procs_len = 0;

typedef struct {
	int pid;
	prev_time_entry_t *entries;
	size_t len;
} prev_thread_map_t;

static prev_thread_map_t g_prev_threads = {0};

static unsigned long long get_prev_ticks(prev_time_entry_t *arr, size_t len, int id, bool *found) {
	for (size_t i = 0; i < len; i++) {
		if (arr[i].id == id) {
			*found = true;
			return arr[i].time_ticks;
		}
	}
	*found = false;
	return 0ULL;
}

static void upsert_prev_ticks(prev_time_entry_t **arr, size_t *len, int id, unsigned long long ticks) {
	for (size_t i = 0; i < *len; i++) {
		if ((*arr)[i].id == id) {
			(*arr)[i].time_ticks = ticks;
			return;
		}
	}

	prev_time_entry_t *narr = (prev_time_entry_t *)realloc(*arr, (*len + 1) * sizeof(prev_time_entry_t));
	if (!narr) {
		return;
	}
	narr[*len].id = id;
	narr[*len].time_ticks = ticks;
	*arr = narr;
	*len += 1;
}

static int compare_cpu_desc(const void *a, const void *b) {
	const proc_info_t *pa = (const proc_info_t *)a;
	const proc_info_t *pb = (const proc_info_t *)b;
	if (pa->cpu_pct < pb->cpu_pct) return 1;
	if (pa->cpu_pct > pb->cpu_pct) return -1;
	return (pa->pid - pb->pid);
}

static int compare_rss_desc(const void *a, const void *b) {
	const proc_info_t *pa = (const proc_info_t *)a;
	const proc_info_t *pb = (const proc_info_t *)b;
	if (pa->rss_kb < pb->rss_kb) return 1;
	if (pa->rss_kb > pb->rss_kb) return -1;
	return (pa->pid - pb->pid);
}

static int compare_thread_cpu_desc(const void *a, const void *b) {
	const thread_info_t *ta = (const thread_info_t *)a;
	const thread_info_t *tb = (const thread_info_t *)b;
	if (ta->cpu_pct < tb->cpu_pct) return 1;
	if (ta->cpu_pct > tb->cpu_pct) return -1;
	return (ta->tid - tb->tid);
}

// Parse /proc/<pid>/stat line. Returns false on parse failure.
static bool parse_stat_line(
	const char *line,
	char *comm_out,
	size_t comm_len,
	char *state_out,
	unsigned long long *utime_out,
	unsigned long long *stime_out,
	long *threads_out,
	long *rss_pages_out
) {
	// pid (comm) state ...
	const char *lparen = strchr(line, '(');
	const char *rparen = strrchr(line, ')');
	if (!lparen || !rparen || rparen <= lparen) {
		return false;
	}

	size_t comm_n = (size_t)(rparen - lparen - 1);
	if (comm_n >= comm_len) {
		comm_n = comm_len - 1;
	}
	memcpy(comm_out, lparen + 1, comm_n);
	comm_out[comm_n] = '\0';

	// After ") ": state then fields
	const char *p = rparen + 2;
	if (!p || !*p) {
		return false;
	}
	*state_out = *p;
	p += 2;

	// Now parse fields 4.. using sscanf on remaining tokens.
	// We need utime (14), stime (15), num_threads (20), rss (24)
	// That corresponds to tokens after state:
	// 4 ppid, 5 pgrp, 6 session, 7 tty_nr, 8 tpgid, 9 flags,
	// 10 minflt, 11 cminflt, 12 majflt, 13 cmajflt,
	// 14 utime, 15 stime, 16 cutime, 17 cstime, 18 priority,
	// 19 nice, 20 num_threads, 21 itrealvalue, 22 starttime,
	// 23 vsize, 24 rss
	unsigned long long utime = 0, stime = 0;
	long threads = 0;
	long rss_pages = 0;

	// Use %* to skip, and long long for large fields.
	int rc = sscanf(
		p,
		"%*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %llu %llu %*lld %*lld %*ld %*ld %ld %*ld %*llu %*llu %*lu %ld",
		&utime,
		&stime,
		&threads,
		&rss_pages
	);
	if (rc != 4) {
		return false;
	}

	*utime_out = utime;
	*stime_out = stime;
	*threads_out = threads;
	*rss_pages_out = rss_pages;
	return true;
}

static bool read_proc_stat(int pid, proc_info_t *out, long page_kb) {
	char path[128];
	snprintf(path, sizeof(path), "/proc/%d/stat", pid);

	char buf[2048];
	if (!read_file_to_buffer(path, buf, sizeof(buf))) {
		return false;
	}

	unsigned long long utime = 0, stime = 0;
	long threads = 0;
	long rss_pages = 0;
	char state = '?';
	char comm[256];
	if (!parse_stat_line(buf, comm, sizeof(comm), &state, &utime, &stime, &threads, &rss_pages)) {
		return false;
	}

	memset(out, 0, sizeof(*out));
	out->pid = pid;
	strncpy(out->comm, comm, sizeof(out->comm) - 1);
	out->state = state;
	out->threads = threads;
	out->proc_time_ticks = utime + stime;
	out->rss_kb = rss_pages * page_kb;
	out->cpu_pct = 0.0;
	return true;
}

proc_info_t *collect_process_snapshot(
	const proc_query_t *query,
	unsigned long long total_cpu_ticks_delta,
	double interval_s,
	size_t *out_count
) {
	(void)interval_s;
	if (out_count) {
		*out_count = 0;
	}

	DIR *d = opendir("/proc");
	if (!d) {
		return NULL;
	}

	long page_kb = sysconf(_SC_PAGESIZE) / 1024;
	if (page_kb <= 0) {
		page_kb = 4;
	}

	size_t cap = 256;
	size_t len = 0;
	proc_info_t *arr = (proc_info_t *)malloc(cap * sizeof(proc_info_t));
	if (!arr) {
		closedir(d);
		return NULL;
	}

	struct dirent *ent;
	while ((ent = readdir(d)) != NULL) {
		if (!is_all_digits(ent->d_name)) {
			continue;
		}

		int pid = atoi(ent->d_name);
		proc_info_t pi;
		if (!read_proc_stat(pid, &pi, page_kb)) {
			continue;
		}

		bool found = false;
		unsigned long long prev = get_prev_ticks(g_prev_procs, g_prev_procs_len, pid, &found);
		unsigned long long delta = (found && pi.proc_time_ticks >= prev) ? (pi.proc_time_ticks - prev) : 0ULL;

		if (total_cpu_ticks_delta > 0ULL) {
			pi.cpu_pct = ((double)delta / (double)total_cpu_ticks_delta) * 100.0;
		} else {
			pi.cpu_pct = 0.0;
		}

		upsert_prev_ticks(&g_prev_procs, &g_prev_procs_len, pid, pi.proc_time_ticks);

		if (len == cap) {
			cap *= 2;
			proc_info_t *narr = (proc_info_t *)realloc(arr, cap * sizeof(proc_info_t));
			if (!narr) {
				break;
			}
			arr = narr;
		}

		arr[len++] = pi;
	}

	closedir(d);

	if (query && query->sort_by_cpu) {
		qsort(arr, len, sizeof(proc_info_t), compare_cpu_desc);
	} else {
		qsort(arr, len, sizeof(proc_info_t), compare_rss_desc);
	}

	int top = (query && query->top_n > 0) ? query->top_n : 10;
	if ((size_t)top < len) {
		len = (size_t)top;
		// Shrink not required.
	}

	if (out_count) {
		*out_count = len;
	}
	return arr;
}

static bool read_thread_stat(int pid, int tid, thread_info_t *out) {
	char path[256];
	snprintf(path, sizeof(path), "/proc/%d/task/%d/stat", pid, tid);

	char buf[2048];
	if (!read_file_to_buffer(path, buf, sizeof(buf))) {
		return false;
	}

	unsigned long long utime = 0, stime = 0;
	long threads = 0;
	long rss_pages = 0;
	char state = '?';
	char comm[256];
	if (!parse_stat_line(buf, comm, sizeof(comm), &state, &utime, &stime, &threads, &rss_pages)) {
		return false;
	}

	(void)threads;
	(void)rss_pages;
	memset(out, 0, sizeof(*out));
	out->tid = tid;
	strncpy(out->comm, comm, sizeof(out->comm) - 1);
	out->state = state;
	out->time_ticks = utime + stime;
	out->cpu_pct = 0.0;
	return true;
}

thread_info_t *collect_thread_snapshot(
	int pid,
	int top_n,
	unsigned long long total_cpu_ticks_delta,
	size_t *out_count
) {
	if (out_count) {
		*out_count = 0;
	}
	if (pid <= 0) {
		return NULL;
	}

	char task_path[128];
	snprintf(task_path, sizeof(task_path), "/proc/%d/task", pid);

	DIR *d = opendir(task_path);
	if (!d) {
		return NULL;
	}

	// Reset map if PID changed.
	if (g_prev_threads.pid != pid) {
		free(g_prev_threads.entries);
		g_prev_threads.entries = NULL;
		g_prev_threads.len = 0;
		g_prev_threads.pid = pid;
	}

	size_t cap = 128;
	size_t len = 0;
	thread_info_t *arr = (thread_info_t *)malloc(cap * sizeof(thread_info_t));
	if (!arr) {
		closedir(d);
		return NULL;
	}

	struct dirent *ent;
	while ((ent = readdir(d)) != NULL) {
		if (!is_all_digits(ent->d_name)) {
			continue;
		}
		int tid = atoi(ent->d_name);
		thread_info_t ti;
		if (!read_thread_stat(pid, tid, &ti)) {
			continue;
		}

		bool found = false;
		unsigned long long prev = get_prev_ticks(g_prev_threads.entries, g_prev_threads.len, tid, &found);
		unsigned long long delta = (found && ti.time_ticks >= prev) ? (ti.time_ticks - prev) : 0ULL;

		if (total_cpu_ticks_delta > 0ULL) {
			ti.cpu_pct = ((double)delta / (double)total_cpu_ticks_delta) * 100.0;
		} else {
			ti.cpu_pct = 0.0;
		}

		upsert_prev_ticks(&g_prev_threads.entries, &g_prev_threads.len, tid, ti.time_ticks);

		if (len == cap) {
			cap *= 2;
			thread_info_t *narr = (thread_info_t *)realloc(arr, cap * sizeof(thread_info_t));
			if (!narr) {
				break;
			}
			arr = narr;
		}
		arr[len++] = ti;
	}

	closedir(d);

	qsort(arr, len, sizeof(thread_info_t), compare_thread_cpu_desc);
	if (top_n <= 0) {
		top_n = 10;
	}
	if ((size_t)top_n < len) {
		len = (size_t)top_n;
	}
	if (out_count) {
		*out_count = len;
	}
	return arr;
}

