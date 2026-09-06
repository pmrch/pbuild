#ifndef THREAD_H
#define THREAD_H

// Shared imports
#include "utils.h"
#include <stdatomic.h>

// Platform-specific stuff
#ifndef _MSC_VER
#include <pthread.h>
#include <spawn.h>

typedef pthread_mutex_t mutex;
typedef pthread_t       thread;

#else
typedef CRITICAL_SECTION mutex;
typedef HANDLE           thread;

#endif

// Convenient definitions
typedef atomic_uint_fast16_t atomic_u16;
typedef atomic_uint_fast64_t atomic_u64;

// Structy definitions
typedef struct {
    mutex     *lock;
    thread    *pool;
    atomic_u16 running;
} ThreadPool;

typedef struct {
    char **stdouts;
    char **stderrs;
} OutputBuffers;

// Function definitions

// clang-format off
ThreadPool* create_thread_pool(usize poolsize);
void free_thread_pool(ThreadPool *tpool);
// clang-format on

// Task-related functions
#ifndef _MSC_VER
i32 prepare_task_unix(posix_spawn_file_actions_t *actions, i32 out_pipe[2], i32 err_pipe[2]);
#endif

#endif
