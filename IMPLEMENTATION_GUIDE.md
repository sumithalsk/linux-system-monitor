# Implementation Guide

This project reads Linux kernel-exposed metrics from `/proc` and prints a periodic snapshot.

## Data Sources

- CPU totals: `/proc/stat`
	- Uses the first `cpu` line, which contains cumulative tick counters.
	- CPU% is computed between two samples using deltas.

- Memory: `/proc/meminfo`
	- Uses `MemTotal` and `MemAvailable`.
	- `used_kb = MemTotal - MemAvailable`.

- Processes: `/proc/[pid]/stat`
	- Parses:
		- `comm` (command name)
		- `state`
		- `utime` + `stime` (CPU time in ticks)
		- `num_threads`
		- `rss` (resident pages)
	- RSS is converted to KB via `pages * (page_size/1024)`.

- Threads for a PID: `/proc/[pid]/task/[tid]/stat`
	- Same parsing approach as process `stat`.

## Periodic Sampling

The main loop sleeps for `--interval-ms` using `nanosleep()`, then reads:

1) CPU totals (previous vs current)
2) Memory snapshot
3) Process snapshot (top N)
4) Optional thread snapshot for `--threads PID`

## CPU% Calculations

### System CPU%

Let:
- $T$ be the sum of CPU tick counters
- $I$ be idle ticks (`idle + iowait`)

Over a sampling interval:

$$\Delta T = T_{cur} - T_{prev}$$
$$\Delta I = I_{cur} - I_{prev}$$
$$CPU\% = 100 * (\Delta T - \Delta I) / \Delta T$$

### Per-process / Per-thread CPU%

For each PID/TID, the tool tracks previous `(utime+stime)` ticks and computes a delta.

Then:

$$procCPU\% = 100 * \Delta procTicks / \Delta totalTicks$$

This is a simple, stable metric that works across multiple cores.

## Notes

- This is a snapshot tool (not a daemon) and favors simple, efficient parsing.
- Some processes/threads may disappear between directory scan and file read; those are skipped.

# Implementation Guide

## Data Sources (/proc)

- CPU: `/proc/stat`
	- Reads the aggregate `cpu` line (user/nice/system/idle/iowait/irq/softirq/steal)
	- Computes CPU busy % between two samples using deltas of total vs idle ticks.

- Memory: `/proc/meminfo`
	- Reads `MemTotal` and `MemAvailable` (and a few extra fields for visibility)
	- Reports used memory as `MemTotal - MemAvailable`.

- Processes: `/proc/[pid]/stat`
	- Parses `comm` (command name), `state`, `utime`, `stime`, `num_threads`, `rss`
	- CPU% is computed as: `(delta_proc_ticks / delta_total_cpu_ticks) * 100`.

- Threads: `/proc/[pid]/task/[tid]/stat`
	- Parses per-thread `utime`, `stime`, `state`, and name.
	- CPU% for threads uses the same delta-based formula.

## Sampling

The main loop sleeps for `--interval-ms` using `nanosleep`, then collects the next snapshot.
To compute CPU usage and per-process/thread CPU%, it stores the previous CPU ticks and previous `utime+stime` values in memory.

