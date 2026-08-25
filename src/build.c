#include <stdio.h>
#include <stddef.h>

#include "build.h"
#include "thread.h"
#include "utils.h"
#include "path.h"
#include "log.h"

#ifndef _MSC_VER
#include <sys/wait.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <spawn.h>

extern char **environ;

static void *compile_one_unix(void *const args) {
    if (args == NULL) {
        perror("Cannot compile file, no args were provided");
        return NULL;
    }

    CompileArgs const *arguments = (CompileArgs const *)args;
    SplitString *argv = split(arguments->final_cmd, (i32)' ');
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
    pthread_mutex_lock(arguments->lock);
    LOG_INFO("Compiling %s", arguments->final_cmd);
    pthread_mutex_unlock(arguments->lock);

    i32 status = posix_spawnp(&pid, argv->strings[0], &actions, NULL, argv->strings, environ);
    waitpid(pid, &status, 0);
    
    if (WIFEXITED(status)) {
        dprintf(STDERR_FILENO, "[WAIT] pid=%d exited status=%d\n", pid, WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        dprintf(STDERR_FILENO, "[WAIT] pid=%d killed by signal=%d\n", pid, WTERMSIG(status));
    }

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


static i32 compile_code_unix(DynStrArr *src_files, const char *cmd, usize num_jobs, const char *cwd) {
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

    while (remaining > 0) {
        if (atomic_load(&tpool->running) < len) {
            CompileArgs *args = (CompileArgs *)malloc(sizeof(CompileArgs));
            if (args == NULL) { free_thread_pool(tpool); return -1; }

            char *target_dir = get_obj_name(*files_ptr, build_dir);
            char *final_cmd = finish_compiler_command(cmd, *files_ptr++, target_dir);
            if (final_cmd == NULL) { free_thread_pool(tpool); return -1; }
            free(target_dir);

            args->final_cmd = final_cmd;
            fill_compile_args(args, &mut, (u16)thread_id);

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
                continue; 
            }
        } else { usleep(500); }
    }

    LOG_DEBUG("EXITED THE FIRST LOOP ON THREAD ID %zu!", thread_id);
    while (thread_id > 0) { pthread_join(tpool->pool[--thread_id], NULL); }

    LOG_DEBUG("EXITED THE SECOND LOOP ON THREAD ID %zu!", thread_id);
    free_thread_pool(tpool);
    return 0;
}

// Caller must free the returned heap-allocated buffer
static char* finish_compiler_command_unix(const char *cmd, const char *src, const char *dest) {
    if (cmd == NULL || src == NULL || dest == NULL) {
        LOG_ERROR("%s", "Couldn't create final compiler string, invalid values provided!");
        return NULL;
    }

    // Without the 15 it's somehow truncated since the string literal format extends it
    usize final_size = (strlen(cmd) + strlen(src) + strlen(dest)) + 16;
    char *final_command = (char *)malloc(final_size);

    if (final_command == NULL) {
        LOG_ERROR("%s", "Couldn't allocate memory for final compiler string");
        return NULL;
    }

    snprintf(final_command, final_size, "%s -c %s -o %s", cmd, src, dest);
    return final_command;
}

#else
static void *compile_one_win(void *const args)  {
    return NULL;
}

#endif

void *compile_one(void *const args) {
    #ifndef _MSC_VER
    return compile_one_unix(args);

    #else
    return compile_one_win(args);

    #endif
}

static i32 prepare_build(char *restrict path, const usize buf_size, const char *cwd) {
    snprintf(path, buf_size, "%s", cwd);
    join_path(path, "build");

    if (!is_path_valid(path)) { 
        LOG_ERROR("Provided path <%s> was invalid, failed to prepare build directory!", path);
        return -1; 
    }

    if (!path_exists(path) && create_directory(path) != 0) {
        LOG_ERROR("%s", "Directory couldn't be created, failed to prepare build directory!");
        return -1;
    }

    return 0;
}

i32 compile_code(const char *base_cmd, const char *cwd, const usize num_jobs) {
    if (base_cmd == NULL || cwd == NULL) {
        LOG_ERROR("%s", "Can't compile code, no cwd or base command was provided!");
        return -1;
    }

    char path_buf[PATH_MAX] = { 0 };
    DynStrArr *target = new_str_vec();
    if (target == NULL) { return -1; }

    i32 prepared_dest = prepare_build(path_buf, sizeof(path_buf), cwd);
    snprintf(path_buf, sizeof(path_buf), "%s", cwd);
    join_path(path_buf, "src");

    i32 files_gathered = gather_source_files(target, path_buf);
    if (files_gathered != 0 || prepared_dest != 0) {
        free_str_vec(target);
        return -1;
    }

    // Platform specific section start
    #ifndef _MSC_VER
    compile_code_unix(target, base_cmd, num_jobs, cwd);

    #else
    compile_code_win();

    #endif

    free_str_vec(target);
    (void)num_jobs;

    return 0;
}


char* finish_compiler_command(const char *cmd, const char *src, const char *dest) {
    #ifndef _MSC_VER
    return finish_compiler_command_unix(cmd, src, dest);

    #else 

    #endif
}

void fill_compile_args(CompileArgs *args, mutex *mut, u16 thread_id) {
    args->lock = mut;
    args->thread_id = thread_id;
}
