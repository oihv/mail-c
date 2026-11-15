Arena* async_arena = 0;
Temp async_temp = {};

/* ---------------------------------------------------------
   Internal types
   --------------------------------------------------------- */

typedef struct AsyncJob AsyncJob;

struct AsyncJob {
  AsyncWorkFn work_fn;
  AsyncCompleteFn complete_fn;
  AsyncResultFreeFn free_fn;

  void* user_data;
  void* result;

  AsyncJob* next;
};

struct Async {
  pthread_t worker;

  pthread_mutex_t job_mutex;
  pthread_cond_t job_cond;

  pthread_mutex_t completion_mutex;

  AsyncJob* job_first;
  AsyncJob* job_last;

  AsyncJob* completion_first;
  AsyncJob* completion_last;

  bool stopping;
};

/* ---------------------------------------------------------
   Queue helpers
   --------------------------------------------------------- */

static void async_queue_push(AsyncJob** first, AsyncJob** last, AsyncJob* job) {
  job->next = NULL;

  if (*last) {
    (*last)->next = job;
  } else {
    *first = job;
  }

  *last = job;
}

static AsyncJob* async_queue_pop(AsyncJob** first, AsyncJob** last) {
  AsyncJob* job = *first;

  if (job) {
    *first = job->next;

    if (!*first) {
      *last = NULL;
    }

    job->next = NULL;
  }

  return job;
}

/* ---------------------------------------------------------
   Completion publishing
   --------------------------------------------------------- */

static void async_publish_completion(Async* async, AsyncJob* job) {
  pthread_mutex_lock(&async->completion_mutex);

  async_queue_push(&async->completion_first, &async->completion_last, job);

  pthread_mutex_unlock(&async->completion_mutex);
}

/* ---------------------------------------------------------
   Worker thread
   --------------------------------------------------------- */

static void* async_worker(void* arg) {
  Async* async = arg;

  for (;;) {
    pthread_mutex_lock(&async->job_mutex);

    /*
     * Sleep until:
     *   - A job becomes available.
     *   - Shutdown is requested.
     */
    while (!async->job_first && !async->stopping) {
      pthread_cond_wait(&async->job_cond, &async->job_mutex);
    }

    /*
     * No more work and shutdown requested.
     */
    if (!async->job_first && async->stopping) {
      pthread_mutex_unlock(&async->job_mutex);
      break;
    }

    AsyncJob* job = async_queue_pop(&async->job_first, &async->job_last);

    pthread_mutex_unlock(&async->job_mutex);

    /*
     * Execute outside the mutex.
     *
     * This is where blocking network operations happen.
     */
    job->result = job->work_fn(job->user_data);

    /*
     * Publish the result for the UI thread.
     */
    async_publish_completion(async, job);
  }

  return NULL;
}

/* ---------------------------------------------------------
   Public API
   --------------------------------------------------------- */

Async* async_create() {
  if (async_arena == NULL) {
    async_arena = arena_alloc(MB(64), KB(64));
  }
  Async* async = arena_push(async_arena, sizeof(*async), 1);

  if (!async) {
    return NULL;
  }

  if (pthread_mutex_init(&async->job_mutex, NULL) != 0) {
    return NULL;
  }

  if (pthread_cond_init(&async->job_cond, NULL) != 0) {
    pthread_mutex_destroy(&async->job_mutex);
    return NULL;
  }

  if (pthread_mutex_init(&async->completion_mutex, NULL) != 0) {
    pthread_cond_destroy(&async->job_cond);
    pthread_mutex_destroy(&async->job_mutex);
    return NULL;
  }

  if (pthread_create(&async->worker, NULL, async_worker, async) != 0) {
    pthread_mutex_destroy(&async->completion_mutex);
    pthread_cond_destroy(&async->job_cond);
    pthread_mutex_destroy(&async->job_mutex);
    return NULL;
  }

  return async;
}

bool async_submit(Async* async, AsyncWorkFn work_fn,
                  AsyncCompleteFn complete_fn, AsyncResultFreeFn free_fn,
                  void* user_data) {
  if (!async || !work_fn || !complete_fn) {
    return false;
  }

  AsyncJob* job = arena_push(async_arena, sizeof(*job), 1);

  if (!job) {
    return false;
  }

  job->work_fn = work_fn;
  job->complete_fn = complete_fn;
  job->free_fn = free_fn;
  job->user_data = user_data;

  pthread_mutex_lock(&async->job_mutex);

  if (async->stopping) {
    pthread_mutex_unlock(&async->job_mutex);
    return false;
  }

  async_queue_push(&async->job_first, &async->job_last, job);

  pthread_cond_signal(&async->job_cond);

  pthread_mutex_unlock(&async->job_mutex);

  return true;
}

size_t async_poll(Async* async, size_t max_count) {
  if (!async) {
    return 0;
  }

  size_t count = 0;

  while (max_count == 0 || count < max_count) {
    pthread_mutex_lock(&async->completion_mutex);

    AsyncJob* job =
        async_queue_pop(&async->completion_first, &async->completion_last);

    pthread_mutex_unlock(&async->completion_mutex);

    if (!job) {
      break;
    }

    /*
     * IMPORTANT:
     * This callback runs on the calling thread,
     * normally your UI thread.
     */
    job->complete_fn(job->result, job->user_data);

    if (job->free_fn) {
      job->free_fn(job->result);
    }

    count++;
  }

  return count;
}

void async_destroy(Async* async) {
  if (!async) {
    return;
  }

  /*
   * Request shutdown.
   */
  pthread_mutex_lock(&async->job_mutex);

  async->stopping = true;

  pthread_cond_signal(&async->job_cond);

  pthread_mutex_unlock(&async->job_mutex);

  /*
   * Wait for the worker to finish.
   *
   * The worker drains already-submitted jobs before exiting.
   */
  pthread_join(async->worker, NULL);

  /*
   * Release completions that the UI never consumed.
   */
  AsyncJob* job;

  while ((job = async_queue_pop(&async->completion_first,
                                &async->completion_last))) {
    if (job->free_fn) {
      job->free_fn(job->result);
    }
  }

  pthread_mutex_destroy(&async->completion_mutex);
  pthread_cond_destroy(&async->job_cond);
  pthread_mutex_destroy(&async->job_mutex);
}
