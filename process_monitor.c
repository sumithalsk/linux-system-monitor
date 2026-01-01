#include "process_monitor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <ctype.h>
#include <unistd.h>

/**
 * Check if string is numeric (PID)
 */
static int is_numeric(const char *str)
{
    if (!str || *str == '\0') {
        return 0;
    }

    for (int i = 0; str[i]; i++) {
        if (!isdigit(str[i])) {
            return 0;
        }
    }

    return 1;
}

/**
 * Parse a single process from /proc/[pid]/stat
 * Format: pid (name) state ppid ...
 */
static int parse_process_stat(int pid, process_info_t *proc)
{
    char path[256];
    FILE *fp = NULL;
    char line[1024];
    char name[256];
    char state;
    unsigned long vsize;
    long rss;
    int result = -1;

    if (!proc) {
        return -1;
    }

    /* Read /proc/[pid]/stat */
    snprintf(path, sizeof(path), "/proc/%d/stat", pid);
    fp = fopen(path, "r");
    if (!fp) {
        return -1;
    }

    if (fgets(line, sizeof(line), fp) != NULL) {
        /* First parse pid, comm, state. comm can contain spaces so it's in parentheses. */
        int fields = sscanf(line, "%d (%255[^)]) %c", &proc->pid, name, &state);
        if (fields == 3) {
            /* Tokenize the remainder after the state field. */
            char *rparen = strrchr(line, ')');
            if (rparen) {
                /* After ')' there is a space, then state, then a space, then numeric fields. */
                char *p = rparen + 1;
                while (*p == ' ') p++;
                if (*p == state) {
                    p++;
                    if (*p == ' ') p++;
                }

                /* Fields after state are 21 numeric tokens (ppid..rss). We need vsize (20th) and rss (21st). */
                int idx = 0;
                char *saveptr = NULL;
                char *tok = strtok_r(p, " ", &saveptr);
                unsigned long parsed_vsize = 0;
                long parsed_rss = 0;

                while (tok) {
                    if (idx == 19) {
                        parsed_vsize = strtoul(tok, NULL, 10);
                    } else if (idx == 20) {
                        parsed_rss = strtol(tok, NULL, 10);
                        break;
                    }
                    idx++;
                    tok = strtok_r(NULL, " ", &saveptr);
                }

                if (idx >= 20) {
                    long page_kb = (long)(sysconf(_SC_PAGESIZE) / 1024);
                    if (page_kb <= 0) page_kb = 4;

                    strncpy(proc->name, name, sizeof(proc->name) - 1);
                    proc->name[sizeof(proc->name) - 1] = '\0';
                    proc->state = state;
                    proc->vsize = parsed_vsize;
                    proc->rss = parsed_rss * page_kb;  /* rss pages -> KB */
                    proc->cpu_usage = 0.0f;
                    result = 0;
                }
            }
        }
    }

    fclose(fp);
    return result;
}

int process_monitor_init(void)
{
    /* No initialization needed for basic process monitoring */
    return 0;
}

int process_monitor_scan(process_info_t **processes, int max_count)
{
    DIR *proc_dir = NULL;
    struct dirent *entry = NULL;
    int process_count = 0;
    process_info_t *proc_list = NULL;

    if (!processes || max_count <= 0) {
        return -1;
    }

    /* Allocate memory for process list */
    proc_list = (process_info_t *)malloc(max_count * sizeof(process_info_t));
    if (!proc_list) {
        perror("Failed to allocate memory for process list");
        return -1;
    }

    /* Open /proc directory */
    proc_dir = opendir(PROC_DIR);
    if (!proc_dir) {
        perror("Failed to open /proc directory");
        free(proc_list);
        return -1;
    }

    /* Scan all entries in /proc */
    while ((entry = readdir(proc_dir)) != NULL && process_count < max_count) {
        /* Look for numeric entries (PIDs) */
        if (is_numeric(entry->d_name)) {
            int pid = atoi(entry->d_name);
            if (parse_process_stat(pid, &proc_list[process_count]) == 0) {
                process_count++;
            }
        }
    }

    closedir(proc_dir);

    *processes = proc_list;
    return process_count;
}

/**
 * Comparison function for qsort - sort by memory (RSS) descending
 */
static int compare_memory(const void *a, const void *b)
{
    const process_info_t *pa = (const process_info_t *)a;
    const process_info_t *pb = (const process_info_t *)b;

    return (int)(pb->rss - pa->rss);
}

/**
 * Comparison function for qsort - sort by CPU usage descending
 */
static int compare_cpu(const void *a, const void *b)
{
    const process_info_t *pa = (const process_info_t *)a;
    const process_info_t *pb = (const process_info_t *)b;

    if (pb->cpu_usage > pa->cpu_usage) return 1;
    if (pb->cpu_usage < pa->cpu_usage) return -1;
    return 0;
}

int process_get_top_by_memory(process_info_t *processes, int count,
                               process_info_t *top_processes, int top_n)
{
    if (!processes || !top_processes || count <= 0 || top_n <= 0) {
        return -1;
    }

    /* Create a copy to sort */
    process_info_t *sorted = (process_info_t *)malloc(count * sizeof(process_info_t));
    if (!sorted) {
        perror("Failed to allocate memory for sorting");
        return -1;
    }

    memcpy(sorted, processes, count * sizeof(process_info_t));

    /* Sort by memory usage */
    qsort(sorted, count, sizeof(process_info_t), compare_memory);

    /* Copy top N processes */
    int copy_count = (top_n < count) ? top_n : count;
    memcpy(top_processes, sorted, copy_count * sizeof(process_info_t));

    free(sorted);
    return copy_count;
}

int process_get_top_by_cpu(process_info_t *processes, int count,
                            process_info_t *top_processes, int top_n)
{
    if (!processes || !top_processes || count <= 0 || top_n <= 0) {
        return -1;
    }

    /* Create a copy to sort */
    process_info_t *sorted = (process_info_t *)malloc(count * sizeof(process_info_t));
    if (!sorted) {
        perror("Failed to allocate memory for sorting");
        return -1;
    }

    memcpy(sorted, processes, count * sizeof(process_info_t));

    /* Sort by CPU usage */
    qsort(sorted, count, sizeof(process_info_t), compare_cpu);

    /* Copy top N processes */
    int copy_count = (top_n < count) ? top_n : count;
    memcpy(top_processes, sorted, copy_count * sizeof(process_info_t));

    free(sorted);
    return copy_count;
}

void process_monitor_cleanup(void)
{
    /* No cleanup needed for basic process monitoring */
}
