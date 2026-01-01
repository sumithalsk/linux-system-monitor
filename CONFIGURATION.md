# Configuration & Tuning Guide

## Configuration Parameters

### common.h Settings

```c
#define REFRESH_INTERVAL 2          /* Seconds between updates */
#define MAX_PROCESSES 256           /* Max processes to track */
```

#### REFRESH_INTERVAL
**Current Value**: 2 seconds

**Adjusting:**
```c
#define REFRESH_INTERVAL 1   /* Faster updates, more CPU usage */
#define REFRESH_INTERVAL 5   /* Slower updates, less CPU usage */
```

**Impact:**
- **Lower values** (1s): More responsive, higher CPU overhead
- **Higher values** (5-10s): Lower overhead, less responsive
- **Default (2s)**: Good balance for most systems

**Recommended Range**: 1-5 seconds

#### MAX_PROCESSES
**Current Value**: 256 processes

**Adjusting:**
```c
#define MAX_PROCESSES 512   /* Track more processes */
#define MAX_PROCESSES 128   /* Limit tracking, lower memory */
```

**Impact:**
- **Lower values**: Less memory, faster scanning
- **Higher values**: More complete process view, more memory
- **Default (256)**: Suitable for most systems (< 10k processes)

**Memory Usage**: ~4KB per process allocated

### Top Processes Display

Edit `main.c` to change number of displayed processes:
```c
int top_count = process_get_top_by_memory(all_processes, proc_count,
                                          top_by_memory, 5);  // <- Change 5 to N
```

## Performance Tuning

### 1. CPU Optimization

#### For Minimal CPU Usage
```c
#define REFRESH_INTERVAL 5          /* Longer intervals */
#define MAX_PROCESSES 128           /* Fewer processes */
```
**Trade-off**: Less responsive, lower accuracy

#### For Real-time Monitoring
```c
#define REFRESH_INTERVAL 1          /* Short intervals */
#define MAX_PROCESSES 512           /* More processes */
```
**Trade-off**: Higher CPU usage, very responsive

### 2. Memory Optimization

#### Current Allocation Strategy
```c
system_metrics_t {
    cpu_stat_t cpu_stats;           /* ~64 bytes */
    memory_stat_t memory_stats;     /* ~40 bytes */
    process_info_t *top_processes;  /* 10 * 512 = 5120 bytes */
    int process_count;
    time_t last_update;
}
```

**Total Per-Context**: ~5.3 KB base + process array

#### Reduce Memory Usage
1. **Reduce top processes count**:
   ```c
   metrics->top_processes = malloc(5 * sizeof(process_info_t));  // Was 10
   ```

2. **Reduce process array size**:
   ```c
   #define MAX_PROCESSES 64  /* Down from 256 */
   ```

3. **Use fixed-size arrays instead of malloc**:
   ```c
   #define MAX_TOP_PROCESSES 5
   process_info_t top[MAX_TOP_PROCESSES];
   ```

### 3. Lock Contention

#### Monitor Lock Wait Time
```c
// Add to utils.c
#include <sys/time.h>

int metrics_lock_timed(shared_context_t *ctx) {
    struct timespec timeout;
    clock_gettime(CLOCK_REALTIME, &timeout);
    timeout.tv_sec += 1;  // 1 second timeout
    
    return pthread_mutex_timedlock(&ctx->mutex, &timeout);
}
```

#### Reduce Contention
- Minimize critical section time
- Update displays less frequently
- Process updates asynchronously

## Thread Scheduling

### CPU Affinity (Optional Enhancement)

Bind threads to specific CPUs:
```c
#define _GNU_SOURCE
#include <sched.h>

void cpu_affinity_example(int core_id)
{
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(core_id, &set);
    
    pthread_setaffinity_np(pthread_self(), sizeof(cpu_set_t), &set);
}
```

### Thread Priorities (Optional)

Set different priorities for threads:
```c
struct sched_param param;
param.sched_priority = 10;
pthread_setschedparam(tid, SCHED_FIFO, &param);
```

## Compilation Optimization

### Release Build
```bash
make release
```

Enables `-O3` optimization for best performance.

### Debug Build
```bash
make debug
```

Includes symbols for debugging without performance optimizations.

## System Resource Limits

### Check Current Limits
```bash
# Max file descriptors
ulimit -n

# Max processes per user
ulimit -u

# Max memory
ulimit -v
```

### For This Application
Typical requirements:
- **File Descriptors**: 10-20 (for /proc files)
- **Processes**: 1 + 4 threads = 5
- **Memory**: 10-50 MB

## Advanced Tuning

### 1. Event-Driven Updates

Instead of fixed intervals, update when data changes:
```c
// Pseudo-code
last_cpu = current_cpu;
while (g_running) {
    current_cpu = read_cpu();
    if (current_cpu != last_cpu) {
        update_metrics();
    }
    usleep(100000);  // Poll every 100ms
}
```

### 2. Batch Processing

Collect multiple metrics before updating display:
```c
for (int i = 0; i < 5; i++) {
    collect_cpu_metrics();
    sleep(REFRESH_INTERVAL / 5);
}
update_display();
```

### 3. Selective Updates

Update only changed metrics:
```c
// Pseudo-code
if (memory_changed) {
    update_memory_display();
}
if (cpu_changed) {
    update_cpu_display();
}
```

### 4. Asynchronous File I/O

Use non-blocking reads:
```c
#include <fcntl.h>

int flags = fcntl(fileno(fp), F_GETFL);
fcntl(fileno(fp), F_SETFL, flags | O_NONBLOCK);
```

## Monitoring Configuration

### /proc Refresh Rates
```c
/* CPU: Accurate up to millisecond precision */
/proc/stat - update once per REFRESH_INTERVAL

/* Memory: Very stable, can update less frequently */
/proc/meminfo - update once per REFRESH_INTERVAL

/* Processes: Changes frequently */
/proc/[pid]/stat - update once per REFRESH_INTERVAL
```

### Display Update Strategy
```c
/* Option 1: Update every iteration */
for (int i = 0; i < REFRESH_INTERVAL; i++) {
    display_metrics();
}

/* Option 2: Update on data change */
if (metrics_changed()) {
    display_metrics();
}
```

## Platform-Specific Notes

### Linux Kernel Versions

#### 2.6+ (Standard Modern Linux)
- Full /proc/stat support
- /proc/meminfo complete
- /proc/[pid]/stat available

#### 3.0+ (Recommended)
- Additional memory fields
- Enhanced CPU accounting
- Better scheduling information

### CPU Architecture

#### x86_64
- 64-bit integer arithmetic
- No special alignment needed

#### ARM
- May require word alignment
- Use portable sscanf parsing

#### RISC-V
- Fully supported
- Standard C library compatible

## Deployment Checklist

- [ ] Compile with optimization: `make release`
- [ ] Test on target system
- [ ] Verify /proc filesystem access
- [ ] Check memory usage under load
- [ ] Monitor CPU usage for overhead
- [ ] Test long-term stability (24+ hours)
- [ ] Verify thread cleanup on exit
- [ ] Test signal handling (Ctrl+C)
- [ ] Check for memory leaks: `valgrind ./system-monitor`

## Performance Analysis

### Valgrind Memory Check
```bash
valgrind --leak-check=full \
         --show-leak-kinds=all \
         --track-origins=yes \
         ./system-monitor
```

### Thread Analysis
```bash
valgrind --tool=helgrind ./system-monitor
```

### CPU Profiling
```bash
perf record ./system-monitor
perf report
```

## Troubleshooting

### High CPU Usage
1. Increase `REFRESH_INTERVAL`
2. Reduce `MAX_PROCESSES`
3. Profile with `perf` to identify bottleneck

### Memory Leaks
1. Run with valgrind
2. Check malloc/free pairs
3. Verify cleanup code executes

### Display Flickering
1. Increase `REFRESH_INTERVAL`
2. Use event-driven updates instead
3. Buffer output before display

### Process Scanning Too Slow
1. Reduce `MAX_PROCESSES`
2. Profile `/proc` access time
3. Consider caching process list

## Resource Recommendations

### Minimal System (Embedded)
```c
#define REFRESH_INTERVAL 5
#define MAX_PROCESSES 64
/* Single top process display */
```

### Standard System (Desktop)
```c
#define REFRESH_INTERVAL 2
#define MAX_PROCESSES 256
/* Top 5 processes display */
```

### High-Performance System
```c
#define REFRESH_INTERVAL 1
#define MAX_PROCESSES 1024
/* Top 10 processes with detailed info */
```

## Output Customization

### Disable ANSI Colors (For Piping)
Edit `main.c` display function:
```c
// Replace:
printf("\033[2J\033[H");  // Clear and home

// With:
printf("\n\n");  // Just newlines
```

### Redirect Output
```bash
./system-monitor > output.log 2>&1
./system-monitor | tee output.log
```

## Long-Running Stability

### For 24/7 Operation
1. Monitor memory for leaks
2. Watch for file descriptor exhaustion
3. Check thread count doesn't grow
4. Verify CPU usage remains stable

### Check Thread Count
```bash
ps -o nlwp -p <pid>
```

### Monitor Memory Growth
```bash
watch -n 5 'ps aux | grep system-monitor'
```
