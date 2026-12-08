#ifndef ASYNC_H
#define ASYNC_H

#include <stdbool.h>
#include <stddef.h>

typedef struct Async Async;

typedef void *(*AsyncWorkFn)(void *user_data);
typedef void (*AsyncCompleteFn)(void *result, void *user_data);
typedef void (*AsyncResultFreeFn)(void *result);

/*
 * Arena that belongs to the job currently running on the worker thread.
 * Work functions allocate their result (and any strings attached to it) here.
 * The arena stays alive until the completion callback has run.
 */
Arena *async_result_arena(void);

/* Create and start the async subsystem. */
Async *async_create();

/* Submit background work. Returns false if submission fails. */
bool async_submit(
    Async *async,
    AsyncWorkFn work_fn,
    AsyncCompleteFn complete_fn,
    AsyncResultFreeFn free_fn,
    void *user_data
);

/*
 * Consume completed jobs on the calling thread.
 * max_count == 0 means consume all available completions.
 *
 * Returns the number of completions processed.
 */
size_t async_poll(Async *async, size_t max_count);

/* Stop the worker, join it, and release remaining results. */
void async_destroy(Async *async);

#endif

