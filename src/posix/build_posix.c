// I/O
#include <stdatomic.h>
#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>

// Threads
#include <spawn.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/wait.h>

// Files
#include <sys/stat.h>
#include <sys/mman.h>

// Dclarations
#include "thread.h"
#include "utils.h"
#include "build.h"
#include "path.h"
#include "log.h"

extern char **environ;

void *compile_one(void *const args) {
    if (args == NULL) {
        perror("Cannot compile file, no args were provided");
        return NULL;
    }

    CompileArgs const *arguments = (CompileArgs const *)args;
    SplitString *argv = split(arguments->final_cmd, ' ');
    if (argv == NULL) { 
        perror("Failed to split argv!");
        return NULL;
    }

    // Create a pipe
    //(pipefd[0] = read end, pipefd[1] = write end)
    int out_pipe[2]; // For stdout
    int err_pipe[2]; // For stderr

    // Setup task output buffers
    posix_spawn_file_actions_t actions;
    i32 prepared = prepare_task_unix(&actions, out_pipe, err_pipe);
    if (prepared != 0) {
        perror("Failed to prepare UNIX task");
        return NULL;
    }

    pid_t pid;
    const char *target_path = argv->strings[argv->num_split - 1];

    pthread_mutex_lock(arguments->lock);
    printf("\x1b[32m[%zu/%zu]\x1b[0m Building C object %s\n", atomic_load(arguments->counter), argv->num_split, target_path);
    atomic_fetch_add(arguments->counter, 1);
    pthread_mutex_unlock(arguments->lock);

    i32 status = posix_spawnp(&pid, argv->strings[0], &actions, NULL, argv->strings, environ);
    waitpid(pid, &status, 0);
    
    if (WIFEXITED(status)) {
        dprintf(STDERR_FILENO, "[WAIT] pid=%d exited status=%d\n", pid, WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        dprintf(STDERR_FILENO, "[WAIT] pid=%d killed by signal=%d\n", pid, WTERMSIG(status));
    }

    // Decrement thread ID
    atomic_fetch_sub(arguments->running, 1);

    // Parent doesn't write to these pipes.
    close(out_pipe[1]);
    close(err_pipe[1]);

    char buf[4096];
    ssize_t n;

    while ((n = read(err_pipe[0], buf, sizeof(buf) - 1)) > 0) {
        buf[n] = '\0';
        dprintf(STDERR_FILENO, "[child stderr] %s", buf);
    }

    pthread_mutex_lock(arguments->lock);
    free_split(argv);
    LOG_VERBOSE("[pipe] err_pipe=%p [0]=%d [1]=%d", (void *)err_pipe, err_pipe[0], err_pipe[1]);
    pthread_mutex_unlock(arguments->lock);

    close(out_pipe[0]);
    close(err_pipe[0]);

    free(arguments->final_cmd);
    free(args);

    posix_spawn_file_actions_destroy(&actions);
    return NULL;
}


i32 compile_project(DynStrArr *src_files, const char *cmd, usize num_jobs, const char *cwd, usize *total_len) {
    if (src_files == NULL || cmd == NULL || cwd == NULL) { return -1; }
    mutex mut = PTHREAD_MUTEX_INITIALIZER;
    char build_dir[PATH_MAX / 2] = { 0 };

    // Leftover slash for preventing the use of another strcat
    snprintf(build_dir, sizeof(build_dir), "%s/%s", cwd, "build"); 
    usize len = (src_files->len < num_jobs) ? src_files->len : num_jobs;

    ThreadPool *tpool = create_thread_pool(len);
    if (tpool == NULL) { return -1; }

    char **files_ptr = src_files->data;
    usize remaining = src_files->len;
    usize thread_id = 0;

    atomic_u64 file_counter;
    atomic_init(&file_counter, 1);

    LOG_DEBUG("Running compilation of %zu files", src_files->len);

    while (remaining > 0) {
        LOG_DEBUG("Iteration %zu", src_files->len - remaining);
        if (atomic_load(&tpool->running) < len) {
            CompileArgs *args = (CompileArgs *)malloc(sizeof(CompileArgs));
            if (args == NULL) { free_thread_pool(tpool); return -1; }
            args->counter = &file_counter;

            char *target_dir = get_obj_name(*files_ptr, build_dir);
            *total_len += strlen(target_dir);

            char *final_cmd = finish_compiler_command(cmd, *files_ptr++, target_dir);
            if (final_cmd == NULL) { free_thread_pool(tpool); return -1; }
            free(target_dir);

            args->final_cmd = final_cmd;
            fill_compile_args(args, &mut, (u16)thread_id, &tpool->running);

            --remaining;
            atomic_fetch_add(&tpool->running, 1);

            pthread_mutex_lock(&mut);
            LOG_DEBUG("ABOUT TO CREATE: tpool=%p pool=%p thread_id=%zu len=%zu args=%p running=%zu",
                (void *)tpool, (void *)tpool->pool, thread_id, len, (void *)args, atomic_load(&tpool->running)
            );

            pthread_mutex_unlock(&mut);
            i32 created = pthread_create(&tpool->pool[thread_id], NULL, compile_one, (void*)args);
            thread_id++;
            
            if (created != 0) { 
                atomic_fetch_sub(&tpool->running, 1);
                --thread_id;
                continue; 
            }
        } else { usleep(500); }
    }

    while (thread_id > 0) { pthread_join(tpool->pool[--thread_id], NULL); }
    free_thread_pool(tpool);
    return 0;
}

i32 link_execurtable(chr *const objects, usize obj_num, chr *const cmd, chr *const cwd) {
    (void)((const void*[]){objects, cmd, cwd});
    (void)obj_num;

    return 0;
}
