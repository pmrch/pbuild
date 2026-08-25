#include <stdlib.h>

#include "log.h"
#include "thread.h"

ThreadPool* create_thread_pool(usize poolsize) {
    ThreadPool *tpool = (ThreadPool *)malloc(sizeof(ThreadPool));
    if (tpool == NULL) {
        LOG_ERROR("%s", "Couldn't allocate memory for thread pool!");
        return  NULL;
    }

    tpool->pool = (thread*)malloc(sizeof(thread) * poolsize);
    if (tpool->pool == NULL) { 
        LOG_ERROR("%s", "Failed to initialize thread pool!");
        return NULL; 
    }

    atomic_init(&(tpool->running), 0);
    return tpool;
}

void free_thread_pool(ThreadPool *tpool) {
    if (tpool == NULL) { return; }
    if (tpool->pool != NULL) { free(tpool->pool); }

    free(tpool);
}

#ifndef _MSC_VER
i32 prepare_task_unix(posix_spawn_file_actions_t *actions, i32 out_pipe[2], i32 err_pipe[2]) {
    if (pipe(out_pipe) < 0 || pipe(err_pipe) < 0) {
        perror("pipe failed");
        LOG_ERROR("%s", "pipe failed");
        return -1;
    }

    // Set up spawn file actions
    i32 inited = posix_spawn_file_actions_init(actions);
    if (inited != 0) {
        perror("posix_spawn_file_actions_init failed");
        close(out_pipe[0]); close(out_pipe[1]);
        close(err_pipe[0]); close(err_pipe[1]);
        return -1;
    }

    // Route child's stdout (1) to out_pipe's write-end
    posix_spawn_file_actions_adddup2(actions, out_pipe[1], STDOUT_FILENO);
    posix_spawn_file_actions_addclose(actions, out_pipe[1]);
    posix_spawn_file_actions_addclose(actions, out_pipe[0]); // Child doesn't need read-end

    // Route child's stderr (2) to err_pipe's write-end
    posix_spawn_file_actions_adddup2(actions, err_pipe[1], STDERR_FILENO);
    posix_spawn_file_actions_addclose(actions, err_pipe[1]);
    posix_spawn_file_actions_addclose(actions, err_pipe[0]); // Child doesn't need read-end

    return 0;
}
#endif
/*void spawn_task(ThreadPool *tpool) {

}*/
