# Quickstart

## Build

```bash
make
```

## Run

```bash
./linux-system-monitor
```

## Common options

- `--interval-ms N` sampling interval
- `--samples N` number of iterations (`0` = run forever)
- `--top N` number of processes/threads to print
- `--sort cpu|mem` sort process list
- `--threads PID` show thread activity for a PID
- `--csv PATH` write per-sample CPU/mem summary

