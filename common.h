#ifndef COMMON_H
#define COMMON_H

#include <time.h>
#include <pthread.h>

/* Configuration constants */
#define REFRESH_INTERVAL 2          /* Seconds between metric updates */
#define MAX_PROCESSES 256           /* Maximum processes to track */
#define PROC_STAT_PATH "/proc/stat"
#define PROC_MEMINFO_PATH "/proc/meminfo"
#define PROC_DIR "/proc"

/* Data structures for shared metrics */
typedef struct {
    unsigned long user;
    unsigned long nice;
    unsigned long system;
    unsigned long idle;
    unsigned long iowait;
    unsigned long irq;
    unsigned long softirq;
} cpu_stat_t;

typedef struct {
    unsigned long total_mem;
    unsigned long available_mem;
    unsigned long free_mem;
    unsigned long cached;
    unsigned long buffers;
} memory_stat_t;

typedef struct {
    int pid;
    char name[256];
    char state;
    unsigned long vsize;
    long rss;
    float cpu_usage;
} process_info_t;

typedef struct {
    cpu_stat_t cpu_stats;
    float cpu_usage_percent;
    memory_stat_t memory_stats;
    float memory_usage_percent;
    float swap_usage_percent;
    process_info_t *top_processes;
    int process_count;
    time_t last_update;
} system_metrics_t;

/* Thread synchronization */
typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t condition;
    system_metrics_t *metrics;
} shared_context_t;

#endif /* COMMON_H */
