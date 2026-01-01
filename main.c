#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <pthread.h>
#include <string.h>

#include "common.h"
#include "cpu_monitor.h"
#include "memory_monitor.h"
#include "process_monitor.h"
#include "utils.h"

/* Global shared context */
static shared_context_t *g_context = NULL;
static volatile int g_running = 1;

/**
 * Signal handler for graceful shutdown
 */
static void signal_handler(int sig)
{
    if (sig == SIGINT || sig == SIGTERM) {
        printf("\n\nShutting down system monitor...\n");
        g_running = 0;
    }
}

/**
 * CPU monitoring thread
 * Reads CPU stats at regular intervals
 */
static void* cpu_monitor_thread(void *arg)
{
    (void)arg;  /* Unused parameter */

    printf("[CPU Monitor] Thread started\n");
    cpu_monitor_init();

    while (g_running) {
        sleep(REFRESH_INTERVAL);

        if (!g_running) break;

        cpu_stat_t sampled = {0};
        float cpu_usage = 0.0f;
        if (cpu_monitor_sample(&sampled, &cpu_usage) != 0) {
            continue;
        }

        /* Update shared metrics */
        if (metrics_lock(g_context) == 0) {
            g_context->metrics->cpu_stats = sampled;
            g_context->metrics->cpu_usage_percent = cpu_usage;
            g_context->metrics->last_update = time(NULL);
            metrics_signal_update(g_context);
            metrics_unlock(g_context);
        }
    }

    cpu_monitor_cleanup();
    printf("[CPU Monitor] Thread exiting\n");
    return NULL;
}

/**
 * Memory monitoring thread
 * Reads memory stats at regular intervals
 */
static void* memory_monitor_thread(void *arg)
{
    (void)arg;  /* Unused parameter */

    printf("[Memory Monitor] Thread started\n");
    memory_monitor_init();

    while (g_running) {
        sleep(REFRESH_INTERVAL);

        if (!g_running) break;

        memory_stat_t stats = {0};
        if (memory_monitor_update(&stats) != 0) {
            continue;
        }

        float mem_percent = -1.0f;
        if (stats.total_mem > 0 && stats.available_mem <= stats.total_mem) {
            unsigned long used_mem = stats.total_mem - stats.available_mem;
            mem_percent = (float)used_mem / (float)stats.total_mem * 100.0f;
        }
        float swap_percent = memory_get_swap_percent();

        /* Update shared metrics */
        if (metrics_lock(g_context) == 0) {
            g_context->metrics->memory_stats = stats;
            g_context->metrics->memory_usage_percent = mem_percent;
            g_context->metrics->swap_usage_percent = swap_percent;
            g_context->metrics->last_update = time(NULL);
            metrics_signal_update(g_context);
            metrics_unlock(g_context);
        }
    }

    memory_monitor_cleanup();
    printf("[Memory Monitor] Thread exiting\n");
    return NULL;
}

/**
 * Process monitoring thread
 * Scans processes and updates top process lists
 */
static void* process_monitor_thread(void *arg)
{
    (void)arg;  /* Unused parameter */

    printf("[Process Monitor] Thread started\n");
    process_monitor_init();

    process_info_t *all_processes = NULL;
    process_info_t *top_by_memory = NULL;

    top_by_memory = (process_info_t *)malloc(5 * sizeof(process_info_t));
    if (!top_by_memory) {
        fprintf(stderr, "[Process Monitor] Failed to allocate memory\n");
        return NULL;
    }

    while (g_running) {
        sleep(REFRESH_INTERVAL);

        if (!g_running) break;

        /* Scan all processes */
        int proc_count = process_monitor_scan(&all_processes, MAX_PROCESSES);

        if (proc_count > 0) {
            /* Get top 5 by memory */
            int top_count = process_get_top_by_memory(all_processes, proc_count,
                                                       top_by_memory, 5);

            /* Update shared metrics */
            if (metrics_lock(g_context) == 0) {
                if (top_count > 0) {
                    if (g_context->metrics->top_processes) {
                        memcpy(g_context->metrics->top_processes,
                               top_by_memory,
                               top_count * sizeof(process_info_t));
                    }
                    g_context->metrics->process_count = top_count;
                }
                g_context->metrics->last_update = time(NULL);
                metrics_signal_update(g_context);
                metrics_unlock(g_context);
            }

            /* Free scanned processes */
            free(all_processes);
            all_processes = NULL;
        }
    }

    if (top_by_memory) {
        free(top_by_memory);
    }
    if (all_processes) {
        free(all_processes);
    }

    process_monitor_cleanup();
    printf("[Process Monitor] Thread exiting\n");
    return NULL;
}

/**
 * Display monitoring information
 */
static void display_metrics(const system_metrics_t *metrics)
{
    char mem_total[32], mem_avail[32], mem_used[32];

    if (!metrics) {
        return;
    }

    /* Clear screen and position cursor */
    printf("\033[2J\033[H");  /* ANSI escape codes for clear and home */

    printf("╔════════════════════════════════════════════════════════════════╗\n");
    printf("║          Linux System Monitor - Real-time Metrics             ║\n");
    printf("╚════════════════════════════════════════════════════════════════╝\n\n");

    /* CPU Information */
    printf("┌─ CPU ──────────────────────────────────────────────────────────┐\n");
        printf("│ Usage: %.1f%%\n", metrics->cpu_usage_percent);
    printf("│ User:  %lu  | Nice:  %lu  | System: %lu  | Idle: %lu\n",
           metrics->cpu_stats.user, metrics->cpu_stats.nice,
           metrics->cpu_stats.system, metrics->cpu_stats.idle);
    printf("└────────────────────────────────────────────────────────────────┘\n\n");

    /* Memory Information */
    memory_format_bytes(metrics->memory_stats.total_mem * 1024, mem_total, sizeof(mem_total));
    memory_format_bytes(metrics->memory_stats.available_mem * 1024, mem_avail, sizeof(mem_avail));

    unsigned long used_mem = metrics->memory_stats.total_mem - metrics->memory_stats.available_mem;
    memory_format_bytes(used_mem * 1024, mem_used, sizeof(mem_used));

    float mem_percent = metrics->memory_usage_percent;

    printf("┌─ Memory ───────────────────────────────────────────────────────┐\n");
    printf("│ Total:     %s\n", mem_total);
    printf("│ Available: %s\n", mem_avail);
    printf("│ Used:      %s (%.1f%%)\n", mem_used, mem_percent);

    if (metrics->memory_stats.cached > 0) {
        char cache_str[32];
        memory_format_bytes(metrics->memory_stats.cached * 1024, cache_str, sizeof(cache_str));
        printf("│ Cached:    %s\n", cache_str);
    }

    printf("└────────────────────────────────────────────────────────────────┘\n\n");

    /* Process Information */
    printf("┌─ Top Processes by Memory ──────────────────────────────────────┐\n");
    printf("│ PID     | Name                 | Memory      | State\n");
    printf("├─────────┼──────────────────────┼─────────────┼───────┤\n");

    for (int i = 0; i < metrics->process_count && i < 5; i++) {
        char mem_str[32];
        memory_format_bytes(metrics->top_processes[i].rss * 1024, mem_str, sizeof(mem_str));
        printf("│ %7d | %-20s | %11s | %c\n",
               metrics->top_processes[i].pid,
               metrics->top_processes[i].name,
               mem_str,
               metrics->top_processes[i].state);
    }

    printf("└────────────────────────────────────────────────────────────────┘\n");

    /* Footer with timestamp */
    printf("\nLast update: %s", ctime(&metrics->last_update));
    printf("Press Ctrl+C to exit.\n");
}

/**
 * Display thread
 * Shows updated metrics to user
 */
static void* display_thread(void *arg)
{
    (void)arg;  /* Unused parameter */

    printf("[Display] Thread started\n\n");

    while (g_running) {
        if (metrics_lock(g_context) == 0) {
            /* Wait for an update signal, but also refresh periodically. */
            (void)metrics_wait_update_timed(g_context, REFRESH_INTERVAL);
            display_metrics(g_context->metrics);
            metrics_unlock(g_context);
        } else {
            sleep(REFRESH_INTERVAL);
        }
    }

    printf("[Display] Thread exiting\n");
    return NULL;
}

/**
 * Main entry point
 */
int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    pthread_t cpu_tid, memory_tid, process_tid, display_tid;
    int result;

    printf("Starting Linux System Monitor...\n");
    printf("Initializing threads...\n\n");

    /* Initialize shared metrics and context */
    system_metrics_t *metrics = system_metrics_create();
    if (!metrics) {
        fprintf(stderr, "Failed to create system metrics\n");
        return EXIT_FAILURE;
    }

    g_context = shared_context_create(metrics);
    if (!g_context) {
        fprintf(stderr, "Failed to create shared context\n");
        system_metrics_destroy(metrics);
        return EXIT_FAILURE;
    }

    /* Setup signal handlers */
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    /* Create monitoring threads */
    result = pthread_create(&cpu_tid, NULL, cpu_monitor_thread, NULL);
    if (result != 0) {
        fprintf(stderr, "Failed to create CPU monitor thread: %s\n", strerror(result));
        goto cleanup;
    }

    result = pthread_create(&memory_tid, NULL, memory_monitor_thread, NULL);
    if (result != 0) {
        fprintf(stderr, "Failed to create memory monitor thread: %s\n", strerror(result));
        goto cleanup;
    }

    result = pthread_create(&process_tid, NULL, process_monitor_thread, NULL);
    if (result != 0) {
        fprintf(stderr, "Failed to create process monitor thread: %s\n", strerror(result));
        goto cleanup;
    }

    result = pthread_create(&display_tid, NULL, display_thread, NULL);
    if (result != 0) {
        fprintf(stderr, "Failed to create display thread: %s\n", strerror(result));
        goto cleanup;
    }

    /* Wait for all threads to complete */
    pthread_join(cpu_tid, NULL);
    pthread_join(memory_tid, NULL);
    pthread_join(process_tid, NULL);
    pthread_join(display_tid, NULL);

    printf("\n\nAll threads terminated successfully.\n");

cleanup:
    /* Cleanup */
    shared_context_destroy(g_context);
    system_metrics_destroy(metrics);

    return EXIT_SUCCESS;
}
