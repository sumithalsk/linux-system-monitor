# Linux System Monitor

A high-performance, multithreaded system monitoring application written in C that continuously tracks CPU usage, memory utilization, and active processes in real-time. The project demonstrates advanced Linux systems programming, POSIX threading, and efficient OS metrics collection.

## Features

### Core Capabilities
- **Real-time CPU Monitoring**: Tracks CPU usage percentage by reading `/proc/stat`
- **Memory Tracking**: Monitors total, available, free, cached, and buffered memory from `/proc/meminfo`
- **Process Scanning**: Periodically scans `/proc` filesystem to identify and track running processes
- **Top Processes**: Displays top 5 processes by memory consumption with detailed information
- **Thread-Safe Operation**: All shared metrics use POSIX mutexes and condition variables
- **Graceful Shutdown**: Handles SIGINT/SIGTERM signals for clean termination

### Design Highlights
- **Modular Architecture**: Separate modules for CPU, memory, and process monitoring
- **Concurrent Threads**: Four independent monitoring threads with synchronized metrics
- **Efficient Resource Usage**: Minimal memory footprint with smart allocation strategies
- **POSIX Thread Safety**: Robust synchronization primitives for race condition prevention
- **Non-blocking Display**: Display updates don't block metric collection
- **Linux Internals**: Deep integration with Linux `/proc` filesystem

## Architecture

### Threading Model
The application uses four independent POSIX threads:

1. **CPU Monitor Thread** (`cpu_monitor_thread`)
   - Runs continuously at `REFRESH_INTERVAL` second intervals
   - Reads `/proc/stat` to calculate CPU usage percentages
   - Updates shared metrics with mutex protection
   - Signals display thread on data changes

2. **Memory Monitor Thread** (`memory_monitor_thread`)
   - Monitors memory statistics from `/proc/meminfo`
   - Tracks total, available, free, cached, and buffered memory
   - Provides swap usage information
   - Thread-safe updates to shared metrics

3. **Process Monitor Thread** (`process_monitor_thread`)
   - Scans `/proc` directory for active processes
   - Parses `/proc/[pid]/stat` for process information
   - Identifies top 5 processes by memory usage
   - Efficient directory scanning with PID validation

4. **Display Thread** (`display_thread`)
   - Waits for metrics updates via condition variables
   - Renders formatted output with ASCII art borders
   - Shows timestamped information
   - Respects refresh intervals to avoid flickering

### Synchronization Strategy
```
shared_context_t {
    pthread_mutex_t mutex        // Protects access to metrics
    pthread_cond_t condition     // Signals updates
    system_metrics_t *metrics    // Shared data
}

Locking Pattern:
    metrics_lock(context)
    ... update metrics ...
    metrics_signal_update(context)  // Notify waiting threads
    metrics_unlock(context)
```

### Module Organization

#### `common.h`
- Shared data structures
- Configuration constants
- Thread synchronization types

#### `cpu_monitor.{h,c}`
- CPU statistics parsing from `/proc/stat`
- CPU usage percentage calculation
- Maintains previous CPU state for delta calculations

#### `memory_monitor.{h,c}`
- Memory statistics from `/proc/meminfo`
- Swap usage tracking
- Human-readable byte formatting

#### `process_monitor.{h,c}`
- Directory scanning of `/proc` filesystem
- Process stat file parsing
- Sorting by memory or CPU usage
- Top N process extraction

#### `utils.{h,c}`
- Thread synchronization wrappers
- Shared context lifecycle management
- Safe string operations
- Resource allocation helpers

## Building

### Prerequisites
- GCC compiler (C99 or later)
- Linux kernel with `/proc` filesystem support
- POSIX threads support (typically glibc)
- Standard C library headers

### Build Commands

```bash
# Standard build
make

# Debug build with symbols
make debug

# Optimized release build
make release

# Clean build artifacts
make clean

# Install system-wide (requires sudo)
make install

# Remove system installation
make uninstall

# View help
make help
```

### Compilation Details
The Makefile uses:
- `-Wall -Wextra` for comprehensive warnings
- `-O2` optimization level for performance
- `-pthread` for threading support
- `-D_GNU_SOURCE` for extended POSIX features

## Usage

### Running the Monitor
```bash
./system-monitor
```

### Command-line Operation
- **Exit**: Press `Ctrl+C` to gracefully shutdown all threads
- **Display**: Updates every 2 seconds (configurable)
- **Refresh**: Metrics collect every 2 seconds per thread

### Configuration
Edit `common.h` to adjust:
- `REFRESH_INTERVAL`: Update frequency in seconds (default: 2)
- `MAX_PROCESSES`: Maximum processes to scan (default: 256)

## Output Format

```
╔════════════════════════════════════════════════════════════════╗
║          Linux System Monitor - Real-time Metrics             ║
╚════════════════════════════════════════════════════════════════╝

┌─ CPU ──────────────────────────────────────────────────────────┐
│ Usage: 12.5%
│ User:  1000  | Nice:  50  | System: 500  | Idle: 8500
└────────────────────────────────────────────────────────────────┘

┌─ Memory ───────────────────────────────────────────────────────┐
│ Total:     15.50 GB
│ Available: 8.25 GB
│ Used:      7.25 GB (46.8%)
│ Cached:    3.50 GB
└────────────────────────────────────────────────────────────────┘

┌─ Top Processes by Memory ──────────────────────────────────────┐
│ PID     | Name                 | Memory      | State
├─────────┼──────────────────────┼─────────────┼───────┤
│    1024 | chrome               | 512.30 MB   | S
│     856 | firefox              | 384.50 MB   | S
│    2048 | code                 | 256.75 MB   | S
│     512 | systemd              | 128.20 MB   | S
│    1337 | bash                 | 64.10 MB    | S
└────────────────────────────────────────────────────────────────┘

Last update: Thu Jan  1 12:34:56 2026
Press Ctrl+C to exit.
```

## Technical Details

### Linux /proc Filesystem Integration

#### CPU Monitoring (`/proc/stat`)
```
cpu  user nice system idle iowait irq softirq ...
```
- Calculates CPU usage: `(work_delta / total_delta) * 100`
- Maintains previous state for delta calculation
- Handles wrap-around of CPU tick counters

#### Memory Monitoring (`/proc/meminfo`)
```
MemTotal:       16384 kB
MemAvailable:    8192 kB
MemFree:         4096 kB
Cached:          3072 kB
Buffers:         1024 kB
SwapTotal:       2048 kB
SwapFree:        2048 kB
```

#### Process Scanning (`/proc/[pid]/stat`)
```
[pid] ([name]) state ... vsize rss ...
```
- PID validation through numeric string checking
- Memory in pages (converted to KB with factor 4)
- Process state character (R/S/D/Z/T/X)

### Thread Safety
- **Mutex Type**: `PTHREAD_MUTEX_ERRORCHECK` for deadlock detection
- **Condition Variables**: Signal on every metric update
- **Broadcast Pattern**: All waiting threads notified simultaneously
- **Error Handling**: Comprehensive return code checking

### Performance Considerations
- Efficient `/proc` directory scanning with early termination
- Memory pre-allocation for process arrays
- Minimal lock contention with read-update-write pattern
- Sleep-based throttling prevents CPU spinning
- Configurable refresh intervals

### Error Handling
- File operation errors reported with perror
- Thread creation failures with strerror details
- Safe string operations with bounds checking
- Graceful degradation on metric collection failures
- Resource cleanup on all error paths

## Code Examples

### Reading CPU Stats
```c
cpu_monitor_init();
float usage = cpu_get_usage_percent();  // Returns 0-100
```

### Thread-Safe Metric Update
```c
metrics_lock(context);
context->metrics->cpu_stats = new_stats;
metrics_signal_update(context);
metrics_unlock(context);
```

### Process Scanning
```c
process_info_t *processes = NULL;
int count = process_monitor_scan(&processes, MAX_PROCESSES);
if (count > 0) {
    // Use processes...
    free(processes);
}
```

## Known Limitations

1. **CPU Usage Accuracy**: Requires minimum time between readings for accurate calculation
2. **Process Sorting**: Sorts entire process list on each update (consider tree structure for large systems)
3. **Memory Tracking**: Per-process memory is RSS (resident set size), not virtual size
4. **Terminal Support**: Uses ANSI escape codes (not compatible with all terminals)
5. **Scalability**: Designed for systems with < 10,000 processes

## Future Enhancements

- **Disk I/O Monitoring**: Add `/proc/diskstats` integration
- **Network Statistics**: Monitor `/proc/net/dev` for interface stats
- **Per-Core CPU Usage**: Break down CPU stats by individual cores
- **Process History**: Track process metrics over time
- **CSV Export**: Output metrics to file for analysis
- **Custom Sampling**: User-adjustable refresh rates
- **Filter Processes**: Option to filter by user/group/command
- **Network Dashboard**: Real-time network interface statistics

## Performance Metrics

| Metric | Value |
|--------|-------|
| Threads | 4 |
| Refresh Interval | 2 seconds |
| Max Processes Tracked | 256 |
| Memory Overhead | ~2-5 MB |
| CPU Overhead | <1% (idle system) |

## License

This project is open source and available for educational and commercial use.

## Author

Created as a demonstration of advanced Linux systems programming, multithreading, and OS internals knowledge.

## Contact & Support

For questions or issues, refer to the code documentation and comments throughout the source files. All functions include detailed documentation explaining behavior, parameters, and return values.
