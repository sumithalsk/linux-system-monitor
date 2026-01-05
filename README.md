# Linux System Monitor & Resource Analyzer (C)

A Linux system utility that monitors CPU usage, memory utilization, process stats, and per-process thread activity by reading from `/proc`.

This project is designed to demonstrate OS concepts (sampling, parsing kernel-exposed metrics, process/thread inspection) and systems programming in C.

## Features

- CPU utilization tracking via `/proc/stat`
- Memory utilization tracking via `/proc/meminfo`
- Process statistics via `/proc/[pid]/stat` (CPU time, RSS, thread count)
- Thread statistics for a given PID via `/proc/[pid]/task/[tid]/stat`
- Periodic sampling using timers (`nanosleep`)
- Basic CLI output and optional CSV logging

## Build (Linux)

```bash
make
./linux-system-monitor --help
```

## Examples

Sample every 1s for 10 samples (default):

```bash
./linux-system-monitor
```

Show top 15 processes by memory, sample every 500ms:

```bash
./linux-system-monitor --interval-ms 500 --samples 20 --top 15 --sort mem
```

Show threads for a PID while also printing top processes:

```bash
./linux-system-monitor --threads 1 --top 10 --sort cpu
```

Write summary CSV:

```bash
./linux-system-monitor --csv out.csv --samples 30
```

## Output Columns

Processes:

- `PID`: process id
- `CPU%`: CPU usage over the last sample interval
- `RSS(MB)`: resident memory in MB
- `THR`: thread count
- `S`: state (e.g., `R`, `S`)
- `CMD`: command name from `/proc/[pid]/stat`

Threads:

- `TID`: thread id
- `CPU%`: CPU usage over the last sample interval
- `S`: thread state
- `NAME`: thread name from `/proc/[pid]/task/[tid]/stat`

