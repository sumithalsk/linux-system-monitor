#ifndef UTILS_H
#define UTILS_H

#include <pthread.h>
#include "common.h"

/* Thread-safe operations */

/**
 * Lock shared metrics for reading/writing
 * Returns 0 on success, -1 on error
 */
int metrics_lock(shared_context_t *ctx);

/**
 * Unlock shared metrics
 * Returns 0 on success, -1 on error
 */
int metrics_unlock(shared_context_t *ctx);

/**
 * Signal waiting threads that metrics were updated
 */
int metrics_signal_update(shared_context_t *ctx);

/**
 * Wait for metrics update notification
 * Returns 0 on success, -1 on error
 */
int metrics_wait_update(shared_context_t *ctx);

/**
 * Wait for metrics update notification with timeout.
 * Must be called with mutex locked.
 * Returns 0 if signaled, 1 if timed out, -1 on error.
 */
int metrics_wait_update_timed(shared_context_t *ctx, int timeout_seconds);

/**
 * Create and initialize shared context
 * Returns pointer to context, or NULL on error
 */
shared_context_t* shared_context_create(system_metrics_t *metrics);

/**
 * Destroy shared context and free resources
 */
void shared_context_destroy(shared_context_t *ctx);

/**
 * Allocate and initialize system metrics structure
 */
system_metrics_t* system_metrics_create(void);

/**
 * Free system metrics and associated resources
 */
void system_metrics_destroy(system_metrics_t *metrics);

/**
 * Safe string copy with bounds checking
 */
void safe_strncpy(char *dest, const char *src, int size);

#endif /* UTILS_H */
