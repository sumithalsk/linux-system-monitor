#include "cpu_monitor.h"
#include "memory_monitor.h"
#include "process_monitor.h"
#include "utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void print_usage(const char *argv0) {
	printf("Linux System Monitor & Resource Analyzer\n\n");
	printf("Usage: %s [options]\n\n", argv0);
	printf("Options:\n");
	printf("  --interval-ms N     Sampling interval in ms (default: 1000)\n");
	printf("  --samples N         Number of samples (default: 10; 0 = run forever)\n");
	printf("  --top N             Show top N processes (default: 10)\n");
	printf("  --sort cpu|mem      Sort processes by CPU%% or RSS memory (default: cpu)\n");
	printf("  --threads PID       Additionally show top threads for PID\n");
	printf("  --csv PATH          Write per-sample CPU/mem summary CSV\n");
	printf("  -h, --help          Show this help\n");
}

static double now_s(void) {
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

int main(int argc, char **argv) {
	int interval_ms = 1000;
	int samples = 10;
	int top_n = 10;
	int threads_pid = -1;
	const char *sort = "cpu";
	const char *csv_path = NULL;

	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
			print_usage(argv[0]);
			return 0;
		}
		if (strcmp(argv[i], "--interval-ms") == 0 && i + 1 < argc) {
			interval_ms = atoi(argv[++i]);
			continue;
		}
		if (strcmp(argv[i], "--samples") == 0 && i + 1 < argc) {
			samples = atoi(argv[++i]);
			continue;
		}
		if (strcmp(argv[i], "--top") == 0 && i + 1 < argc) {
			top_n = atoi(argv[++i]);
			continue;
		}
		if (strcmp(argv[i], "--sort") == 0 && i + 1 < argc) {
			sort = argv[++i];
			continue;
		}
		if (strcmp(argv[i], "--threads") == 0 && i + 1 < argc) {
			threads_pid = atoi(argv[++i]);
			continue;
		}
		if (strcmp(argv[i], "--csv") == 0 && i + 1 < argc) {
			csv_path = argv[++i];
			continue;
		}

		fprintf(stderr, "Unknown/invalid arg: %s\n", argv[i]);
		print_usage(argv[0]);
		return 2;
	}

	bool sort_by_cpu = (strcmp(sort, "cpu") == 0);
	if (!sort_by_cpu && strcmp(sort, "mem") != 0) {
		fprintf(stderr, "--sort must be cpu or mem\n");
		return 2;
	}

	FILE *csv = NULL;
	if (csv_path) {
		csv = fopen(csv_path, "w");
		if (!csv) {
			perror("fopen csv");
			return 2;
		}
		fprintf(csv, "t_s,cpu_pct,mem_used_kb,mem_total_kb\n");
		fflush(csv);
	}

	cpu_times_t prev_cpu;
	cpu_times_t cur_cpu;
	if (!read_cpu_times(&prev_cpu)) {
		fprintf(stderr, "Failed to read /proc/stat\n");
		return 1;
	}

	double last_t = now_s();
	int iter = 0;

	while (samples == 0 || iter < samples) {
		sleep_ms(interval_ms);
		double cur_t = now_s();
		double interval_s = cur_t - last_t;
		last_t = cur_t;

		if (!read_cpu_times(&cur_cpu)) {
			fprintf(stderr, "Failed to read /proc/stat\n");
			break;
		}

		unsigned long long total_prev = cpu_total_ticks(&prev_cpu);
		unsigned long long total_cur = cpu_total_ticks(&cur_cpu);
		unsigned long long total_delta = (total_cur >= total_prev) ? (total_cur - total_prev) : 0ULL;

		double cpu_pct = cpu_usage_percent(&prev_cpu, &cur_cpu);
		prev_cpu = cur_cpu;

		mem_info_t mem;
		if (!read_mem_info(&mem)) {
			fprintf(stderr, "Failed to read /proc/meminfo\n");
			break;
		}
		long mem_used_kb = mem.mem_total_kb - mem.mem_available_kb;

		printf("\n[t=%.1fs] CPU: %5.1f%% | Mem: %ld/%ld MB\n",
			(double)(iter + 1) * (double)interval_ms / 1000.0,
			cpu_pct,
			mem_used_kb / 1024,
			mem.mem_total_kb / 1024
		);

		if (csv) {
			fprintf(csv, "%.3f,%.3f,%ld,%ld\n", (double)(iter + 1) * (double)interval_ms / 1000.0, cpu_pct, mem_used_kb, mem.mem_total_kb);
			fflush(csv);
		}

		proc_query_t q;
		q.top_n = top_n;
		q.sort_by_cpu = sort_by_cpu;

		size_t nprocs = 0;
		proc_info_t *procs = collect_process_snapshot(&q, total_delta, interval_s, &nprocs);
		if (procs) {
			printf("Top %zu processes by %s:\n", nprocs, sort_by_cpu ? "CPU" : "RSS");
			printf("  PID   CPU%%   RSS(MB)  THR  S  CMD\n");
			for (size_t i = 0; i < nprocs; i++) {
				printf("%6d %6.2f %8.1f %5ld  %c  %s\n",
					procs[i].pid,
					procs[i].cpu_pct,
					(double)procs[i].rss_kb / 1024.0,
					procs[i].threads,
					procs[i].state,
					procs[i].comm
				);
			}
			free(procs);
		}

		if (threads_pid > 0) {
			size_t nthr = 0;
			thread_info_t *thr = collect_thread_snapshot(threads_pid, top_n, total_delta, &nthr);
			if (thr) {
				printf("\nTop %zu threads for PID %d by CPU%%:\n", nthr, threads_pid);
				printf("  TID   CPU%%  S  NAME\n");
				for (size_t i = 0; i < nthr; i++) {
					printf("%6d %6.2f  %c  %s\n", thr[i].tid, thr[i].cpu_pct, thr[i].state, thr[i].comm);
				}
				free(thr);
			} else {
				printf("\n(threads) Unable to read threads for PID %d\n", threads_pid);
			}
		}

		iter++;
	}

	if (csv) {
		fclose(csv);
	}

	return 0;
}

