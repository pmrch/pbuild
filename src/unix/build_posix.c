// I/O
//#include <errno.h>
#include <stdio.h>
#include <fcntl.h>
#include <stdlib.h>

// Threads
#include <spawn.h>
//#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/wait.h>

// Files
#include <sys/stat.h>
#include <sys/mman.h>

// Dclarations
#include "utils.h"
#include "build.h"
#include "path.h"
#include "log.h"

/* Former table for unused code

static const char include[8] = "include";
static const usize ilen = sizeof(include) - 1;

static const char *win32_headers[] = {
    "Windows.h", "windows.h", "winbase.h", "winnt.h", "winsock2.h", "ws2tcpip.h", "conio.h","io.h", 
    "direct.h", "process.h", "intrin.h", "crtdbg.h", "malloc.h", "share.h", "sys/locking.h",
    "immintrin.h"
};
*/

#define IN_WIN32_HEADERS(str, len, p ) \
    contains_raw((const void**)win32_headers, sizeof(win32_headers) / sizeof(win32_headers[0]), str, len, p)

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
    pthread_mutex_lock(arguments->lock);
    //LOG_INFO("Compiling %s", arguments->final_cmd);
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


i32 compile_project(DynStrArr *src_files, const char *cmd, usize num_jobs, const char *cwd) {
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

/* Please do not touch, broken code, not applicable

bool has_msvc_headers(const char *const path, char *headers[MAX_HEADERS]) {
    if (path == NULL || *path == '\0' || headers == NULL) { return false; }

    i32 fd = open(path, O_RDONLY);
    if (fd == -1) { 
        LOG_ERROR("File at <%s> couldn't be opened. Reason: %s", path, strerror(errno)); 
        return false;
    }
    
    struct stat sb;
    if (fstat(fd, &sb) == -1) { 
        LOG_ERROR("File at <%s> with descriptor <%d> metadata read failed. Reason: %s", path, fd, strerror(errno)); 
        return false;
    }

    // Map the file into memory read-only
    usize size = (usize)sb.st_size;
    char *addr = (char*)mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);
    
    if (addr == MAP_FAILED) {
        LOG_ERROR("mmap failed reading file at <%s>: %s", path, strerror(errno));
        return 0;
    }

    char *line_start = addr;
    bool found_header = false;
    usize counter = 0;
    
    for (usize i = 0; i < size; i++) {
        // Get line
        if (addr[i] == '\n' || i == size - 1) {
            char *line_end = &addr[i];

            // Roll back by one before the \r carriage
            if (i > 0 && addr[i - 1] == '\r') { --line_end; }

            // Get the line length
            if (i + 1 < size) { line_start = &addr[i + 1]; }
            usize line_len = (usize)(line_end - line_start);

            // Check header in line
            const char *hash_sign = (char*)memchr(line_start, '#', line_len);
            if (hash_sign == NULL || *hash_sign == '\0') { continue; }
            
            // Skip the hash
            ++hash_sign;

            // Check if include
            bool isinclude = true;
            for (usize j = 0; j < ilen; j++) {
                if (hash_sign[j] != include[j]) { isinclude = false; break; }
            }

            if (!isinclude) { continue; }

            // Calculate offset from start of the string
            usize offset = (usize)(hash_sign - line_start);

            // Look for non-chevron includes
            const char *dquote_start = (const char *)memchr(hash_sign, '"', (line_len - offset));
            if (dquote_start != NULL) {
                // Pre-increment to skip the double quote
                ++dquote_start;

                const char *str_ptr = dquote_start;
                usize hlen = 0;

                while (*str_ptr++ != '"') { ++hlen; }
                const char *h[MAX_HEADERS]= { 0 };
                for (usize k = 0; k < counter + 1; k++) { h[k] = headers[k]; }

                bool added = contains_raw((const void**)h, counter + 1, dquote_start, hlen, path);
                if (counter + 1 < MAX_HEADERS && !added) {
                    headers[counter] = (char*)malloc((sizeof(char) * hlen) + 1);

                    if (headers[counter] != NULL) {
                        //printf("Found %.*s | file %s\n", (i32)hlen, dquote_start, path);
                        memcpy(headers[counter], dquote_start, hlen);
                        headers[counter++][hlen] = '\0';
                    }
                }
            }

            // Look for opening chevron of system header imports
            const char *chevron_open = (const char *)memchr(hash_sign, '<', (line_len - offset));
            if (chevron_open == NULL) { continue; }

            // Increment to skip the opening chevron itself and update offset
            offset = (usize)(++chevron_open - line_start);

            // Then check closing chevron of the import
            const char *chevron_close = (const char *)memchr(chevron_open, '>', (line_len - offset));
            if (chevron_close == NULL) { continue; }

            // Decrement to roll back before the closing chevron and update offset
            offset = (usize)(chevron_close - line_start);

            // Check if a header has been found
            if (*chevron_open == '\0' || *chevron_close == '\0') { continue; }
            usize header_len = (usize)(chevron_close - chevron_open);

            bool matches = IN_WIN32_HEADERS(chevron_open, header_len, path);
            if (matches) {
                found_header = true;
                break;
            }
        }
    }

    munmap(addr, size);
    close(fd);

    return found_header;
}
*/
