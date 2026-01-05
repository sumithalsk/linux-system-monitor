# Configuration

This tool is configured via CLI flags.

## Options

- `--interval-ms N`
	- Sampling interval in milliseconds.
	- Default: `1000`.

- `--samples N`
	- Number of samples to collect.
	- Default: `10`.
	- Use `0` to run forever.

- `--top N`
	- Number of processes/threads to print.
	- Default: `10`.

- `--sort cpu|mem`
	- Sort the process table.
	- `cpu`: by CPU% over the last interval (default)
	- `mem`: by resident memory (RSS)

- `--threads PID`
	- Also print per-thread activity for the given process id.

- `--csv PATH`
	- Write a per-sample summary CSV with columns:
		- `t_s,cpu_pct,mem_used_kb,mem_total_kb`

