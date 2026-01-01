#include "utils.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <time.h>

int metrics_lock(shared_context_t *ctx)
{
    if (!ctx) {
        return -1;
    }

    int result = pthread_mutex_lock(&ctx->mutex);
    if (result != 0) {
        fprintf(stderr, "Failed to lock mutex: %s\n", strerror(result));
        return -1;
    }

    return 0;
}

int metrics_unlock(shared_context_t *ctx)
{
    if (!ctx) {
        return -1;
    }

    int result = pthread_mutex_unlock(&ctx->mutex);
    if (result != 0) {
        fprintf(stderr, "Failed to unlock mutex: %s\n", strerror(result));
        return -1;
    }

    return 0;
}

int metrics_signal_update(shared_context_t *ctx)
{
    if (!ctx) {
        return -1;
    }

    int result = pthread_cond_broadcast(&ctx->condition);
    if (result != 0) {
        fprintf(stderr, "Failed to signal condition variable: %s\n", strerror(result));
        return -1;
    }

    return 0;
}

int metrics_wait_update(shared_context_t *ctx)
{
    if (!ctx) {
        return -1;
    }

    int result = pthread_cond_wait(&ctx->condition, &ctx->mutex);
    if (result != 0) {
        fprintf(stderr, "Failed to wait on condition variable: %s\n", strerror(result));
        return -1;
    }

    return 0;
}

int metrics_wait_update_timed(shared_context_t *ctx, int timeout_seconds)
{
    if (!ctx || timeout_seconds < 0) {
        return -1;
    }

    struct timespec ts;
    if (clock_gettime(CLOCK_REALTIME, &ts) != 0) {
        perror("clock_gettime failed");
        return -1;
    }

    ts.tv_sec += timeout_seconds;

    int result = pthread_cond_timedwait(&ctx->condition, &ctx->mutex, &ts);
    if (result == 0) {
        return 0;
    }
    if (result == ETIMEDOUT) {
        return 1;
    }

    fprintf(stderr, "Failed to timed-wait on condition variable: %s\n", strerror(result));
    return -1;
}

shared_context_t* shared_context_create(system_metrics_t *metrics)
{
    shared_context_t *ctx = NULL;
    pthread_mutexattr_t mutex_attr;
    pthread_condattr_t cond_attr;
    int result;

    if (!metrics) {
        return NULL;
    }

    ctx = (shared_context_t *)malloc(sizeof(shared_context_t));
    if (!ctx) {
        perror("Failed to allocate shared context");
        return NULL;
    }

    /* Initialize mutex attributes */
    result = pthread_mutexattr_init(&mutex_attr);
    if (result != 0) {
        fprintf(stderr, "Failed to init mutex attributes: %s\n", strerror(result));
        free(ctx);
        return NULL;
    }

    /* Set error checking for deadlock detection */
    pthread_mutexattr_settype(&mutex_attr, PTHREAD_MUTEX_ERRORCHECK);

    /* Initialize mutex */
    result = pthread_mutex_init(&ctx->mutex, &mutex_attr);
    pthread_mutexattr_destroy(&mutex_attr);

    if (result != 0) {
        fprintf(stderr, "Failed to init mutex: %s\n", strerror(result));
        free(ctx);
        return NULL;
    }

    /* Initialize condition variable attributes */
    result = pthread_condattr_init(&cond_attr);
    if (result != 0) {
        fprintf(stderr, "Failed to init condition attributes: %s\n", strerror(result));
        pthread_mutex_destroy(&ctx->mutex);
        free(ctx);
        return NULL;
    }

    /* Initialize condition variable */
    result = pthread_cond_init(&ctx->condition, &cond_attr);
    pthread_condattr_destroy(&cond_attr);

    if (result != 0) {
        fprintf(stderr, "Failed to init condition variable: %s\n", strerror(result));
        pthread_mutex_destroy(&ctx->mutex);
        free(ctx);
        return NULL;
    }

    ctx->metrics = metrics;

    return ctx;
}

void shared_context_destroy(shared_context_t *ctx)
{
    if (!ctx) {
        return;
    }

    pthread_cond_destroy(&ctx->condition);
    pthread_mutex_destroy(&ctx->mutex);
    free(ctx);
}

system_metrics_t* system_metrics_create(void)
{
    system_metrics_t *metrics = NULL;

    metrics = (system_metrics_t *)malloc(sizeof(system_metrics_t));
    if (!metrics) {
        perror("Failed to allocate system metrics");
        return NULL;
    }

    memset(metrics, 0, sizeof(system_metrics_t));

    /* Allocate space for top processes */
    metrics->top_processes = (process_info_t *)malloc(10 * sizeof(process_info_t));
    if (!metrics->top_processes) {
        perror("Failed to allocate top processes array");
        free(metrics);
        return NULL;
    }

    metrics->process_count = 0;
    metrics->last_update = 0;

    return metrics;
}

void system_metrics_destroy(system_metrics_t *metrics)
{
    if (!metrics) {
        return;
    }

    if (metrics->top_processes) {
        free(metrics->top_processes);
    }

    free(metrics);
}

void safe_strncpy(char *dest, const char *src, int size)
{
    if (!dest || !src || size <= 0) {
        return;
    }

    strncpy(dest, src, size - 1);
    dest[size - 1] = '\0';
}
