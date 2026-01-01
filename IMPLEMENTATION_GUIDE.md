# Implementation Guide - Linux System Monitor

## Overview
This guide explains the complete implementation of a multithreaded system monitor in C, covering threading strategies, synchronization patterns, and Linux internals integration.

## Project Structure

```
linux-system-monitor/
├── main.c                    # Entry point, thread management
├── cpu_monitor.c/h          # CPU statistics collection
├── memory_monitor.c/h       # Memory metrics from /proc/meminfo
├── process_monitor.c/h      # Process scanning and sorting
├── utils.c/h                # Thread synchronization utilities
├── common.h                 # Shared data structures
├── Makefile                 # Build system
└── README.md               # User documentation
```

## Core Concepts

### 1. Multithreading Strategy

#### Thread Creation
```c
pthread_create(&thread_id, NULL, thread_function, arg)
```

Each thread runs independently:
- **CPU Monitor**: Reads CPU stats, updates metrics
- **Memory Monitor**: Reads memory stats, updates metrics
- **Process Monitor**: Scans processes, identifies top consumers
- **Display**: Renders output when metrics update

#### Thread Coordination
Threads synchronize using:
```
Mutex (pthread_mutex_t)
  └─> Protects shared_context_t
      └─> Access to system_metrics_t

Condition Variable (pthread_cond_t)
  └─> Signals updates to waiting threads
      └─> Used by display thread to await data
```

### 2. Synchronization Primitives

#### Mutex Lock/Unlock Pattern
```c
int metrics_lock(shared_context_t *ctx)
{
    return pthread_mutex_lock(&ctx->mutex);
}

int metrics_unlock(shared_context_t *ctx)
{
    return pthread_mutex_unlock(&ctx->mutex);
}
```

**Usage Pattern:**
```c
metrics_lock(context);           // Acquire lock
// Critical section - modify metrics
metrics_signal_update(context);  // Notify others
metrics_unlock(context);         // Release lock
```

#### Condition Variable Signaling
```c
int metrics_signal_update(shared_context_t *ctx)
{
    // Wake ALL waiting threads
    return pthread_cond_broadcast(&ctx->condition);
}

int metrics_wait_update(shared_context_t *ctx)
{
    // Release mutex and wait, reacquire on wake
    return pthread_cond_wait(&ctx->condition, &ctx->mutex);
}
```

**Important**: `pthread_cond_wait()` automatically:
1. Releases mutex
2. Blocks until signaled
3. Reacquires mutex before returning

### 3. CPU Monitoring Implementation

#### /proc/stat Format
```
cpu  user nice system idle iowait irq softirq ...
```

#### Algorithm
```
1. Read current CPU stats (S1)
2. Calculate: 
   - Total ticks = user + nice + system + idle + iowait + irq + softirq
   - Work ticks = user + nice + system + iowait + irq + softirq
3. Calculate deltas from previous reading:
   - delta_total = current_total - previous_total
   - delta_work = current_work - previous_work
4. CPU% = (delta_work / delta_total) * 100
5. Save current as previous for next calculation
```

#### Implementation
```c
static cpu_stat_t prev_stats = {0};  // Static for persistence
static unsigned long prev_total = 0;

float cpu_get_usage_percent(void)
{
    cpu_stat_t current_stats = {0};
    
    // Get new reading
    cpu_monitor_update(&current_stats);
    
    // Calculate deltas
    unsigned long delta_total = current_total - prev_total;
    unsigned long delta_work = current_work - prev_work;
    
    // Percentage calculation
    float usage = (float)delta_work / delta_total * 100.0;
    
    // Save for next iteration
    prev_stats = current_stats;
    prev_total = current_total;
    
    return usage;
}
```

### 4. Memory Monitoring Implementation

#### /proc/meminfo Parsing
```c
FILE *fp = fopen(PROC_MEMINFO_PATH, "r");
char line[256];

while (fgets(line, sizeof(line), fp) != NULL) {
    char key[64];
    unsigned long value;
    
    // Parse: "KeyName:    value kB"
    if (sscanf(line, "%63[^:]: %lu", key, &value) == 2) {
        if (strcmp(key, "MemTotal") == 0) {
            stats->total_mem = value;
        }
        // ... handle other fields
    }
}
```

#### Key Metrics
- **MemTotal**: Total usable RAM
- **MemAvailable**: Estimate of available memory (preferred over MemFree)
- **MemFree**: Unused RAM
- **Cached**: Recently accessed file data
- **Buffers**: Block device cache
- **SwapTotal/SwapFree**: Virtual memory

#### Usage Calculation
```
Used = MemTotal - MemAvailable
Usage% = (Used / MemTotal) * 100
```

### 5. Process Monitoring Implementation

#### Directory Scanning
```c
DIR *proc_dir = opendir("/proc");
struct dirent *entry;

while ((entry = readdir(proc_dir)) != NULL) {
    // Check if entry is numeric (PID)
    if (is_numeric(entry->d_name)) {
        int pid = atoi(entry->d_name);
        // Parse /proc/[pid]/stat
    }
}
closedir(proc_dir);
```

#### /proc/[pid]/stat Parsing
```
[pid] ([comm]) [state] [ppid] ... [vsize] [rss] ...

Format string:
"%d (%255[^)]) %c ... %lu %ld"
 ↓    ↓         ↓       ↓    ↓
pid  name     state   vsize rss
```

#### Memory Usage
```c
// In /proc/[pid]/stat, rss is in pages
// Convert to KB:
process->rss = rss * 4;  // Assuming 4KB pages
```

#### Top N Sorting
```c
// Create copy to preserve order
process_info_t *sorted = malloc(count * sizeof(process_info_t));
memcpy(sorted, processes, count * sizeof(process_info_t));

// Sort by memory (RSS) descending
qsort(sorted, count, sizeof(process_info_t), compare_memory);

// Copy top N
memcpy(top_processes, sorted, top_n * sizeof(process_info_t));
free(sorted);
```

### 6. Thread Lifecycle

#### Initialization
```c
/* Create metrics structure */
system_metrics_t *metrics = system_metrics_create();

/* Create synchronization context */
shared_context_t *ctx = shared_context_create(metrics);

/* Create threads */
pthread_create(&cpu_tid, NULL, cpu_monitor_thread, NULL);
pthread_create(&memory_tid, NULL, memory_monitor_thread, NULL);
pthread_create(&process_tid, NULL, process_monitor_thread, NULL);
pthread_create(&display_tid, NULL, display_thread, NULL);
```

#### Signal Handling
```c
signal(SIGINT, signal_handler);   // Ctrl+C
signal(SIGTERM, signal_handler);  // kill -TERM

void signal_handler(int sig)
{
    if (sig == SIGINT || sig == SIGTERM) {
        g_running = 0;  // Signal all threads to exit
    }
}
```

#### Thread Loop Pattern
```c
void* monitor_thread(void *arg)
{
    init_monitor();  // Setup
    
    while (g_running) {
        sleep(REFRESH_INTERVAL);
        if (!g_running) break;
        
        // Collect metrics
        collect_metrics();
        
        // Update shared data
        metrics_lock(context);
        copy_to_shared_metrics();
        metrics_signal_update(context);
        metrics_unlock(context);
    }
    
    cleanup_monitor();
    return NULL;
}
```

#### Cleanup
```c
/* Wait for all threads */
pthread_join(cpu_tid, NULL);
pthread_join(memory_tid, NULL);
pthread_join(process_tid, NULL);
pthread_join(display_tid, NULL);

/* Destroy synchronization objects */
shared_context_destroy(context);
system_metrics_destroy(metrics);
```

## Error Handling Strategy

### Return Codes
```c
int function() {
    if (error_condition) {
        return -1;  // Failure
    }
    return 0;       // Success
}
```

### Thread Errors
```c
int result = pthread_create(&tid, NULL, func, arg);
if (result != 0) {
    fprintf(stderr, "Error: %s\n", strerror(result));
    return EXIT_FAILURE;
}
```

### File Operations
```c
FILE *fp = fopen(path, "r");
if (!fp) {
    perror("Failed to open file");  // Prints error with context
    return -1;
}
```

### Safe String Operations
```c
void safe_strncpy(char *dest, const char *src, int size)
{
    if (!dest || !src || size <= 0) return;
    
    strncpy(dest, src, size - 1);
    dest[size - 1] = '\0';  // Always null-terminate
}
```

## Performance Optimization

### 1. Memory Allocation
- Pre-allocate arrays for process lists
- Reuse buffers for file reading
- Avoid repeated allocations in loops

### 2. Thread Synchronization
- Minimize lock holding time
- Use condition variables instead of polling
- Broadcast instead of multiple signals

### 3. File I/O
- Buffer file reads (standard buffering)
- Close files promptly
- Use stack buffers for small reads

### 4. Sorting
- Only sort when displaying top processes
- Limit to top 5-10 for speed
- Consider pre-sorting strategies

## Debugging Techniques

### Mutex Deadlock Detection
```c
pthread_mutexattr_t attr;
pthread_mutexattr_init(&attr);
pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK);
pthread_mutex_init(&mutex, &attr);
```

### Thread Identification
```c
pthread_t tid = pthread_self();
printf("In thread: %lu\n", tid);
```

### Lock Contention Monitoring
Add timestamps before/after lock:
```c
gettimeofday(&before, NULL);
metrics_lock(context);
gettimeofday(&after, NULL);
// Calculate lock wait time
```

## Testing

### Unit Testing
Test individual modules:
```bash
# CPU monitoring
gcc -c cpu_monitor.c -o cpu_monitor.o
gcc test_cpu.c cpu_monitor.o -o test_cpu
./test_cpu
```

### Thread Safety Testing
```c
// Create multiple threads accessing shared data
// Verify no race conditions
// Check for deadlocks with timeouts
```

### /proc Filesystem Testing
```bash
# Check available data
cat /proc/stat
cat /proc/meminfo
ls /proc/[pid]/stat
```

## Compilation and Linking

### GCC Flags Explained
```
-Wall           # Enable most warnings
-Wextra         # Enable extra warnings
-O2             # Optimize for speed
-pthread        # Link POSIX threads library
-D_GNU_SOURCE   # Enable GNU extensions
```

### Linker Requirements
```c
gcc ... -lpthread  // Link pthread library
                   // Must come AFTER source files
```

## Best Practices

1. **Always lock before accessing shared data**
   ```c
   metrics_lock(ctx);
   access_shared_data();
   metrics_unlock(ctx);
   ```

2. **Check all return codes**
   ```c
   if (pthread_create(...) != 0) {
       // Handle error
   }
   ```

3. **Initialize structures before use**
   ```c
   system_metrics_t *m = system_metrics_create();
   if (!m) return NULL;
   ```

4. **Clean up resources**
   ```c
   // Free allocated memory
   // Destroy mutexes and condition variables
   // Close files
   ```

5. **Signal handling**
   ```c
   signal(SIGINT, signal_handler);
   signal(SIGTERM, signal_handler);
   ```

## Common Pitfalls

1. **Accessing data without lock** → Race conditions
2. **Holding lock too long** → Deadlocks
3. **Not checking function return codes** → Silent failures
4. **Buffer overflows** → Use bounds checking
5. **Not null-terminating strings** → Undefined behavior
6. **Memory leaks** → Always free allocated memory

## References

- POSIX Threads: `man pthread`
- Mutex Operations: `man pthread_mutex_lock`
- Condition Variables: `man pthread_cond_wait`
- /proc filesystem: `man proc`
- CPU stats calculation: Linux kernel documentation
