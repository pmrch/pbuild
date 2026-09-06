#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>

#include "build.h"
#include "thread.h"
#include "utils.h"
#include "path.h"
#include "log.h"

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

i32 compile_code(const char *base_cmd, const char *cwd, const usize num_jobs, usize *obj_len, Lang language) {
    LOG_INFO("%s", "Starting project compilation");
    if (base_cmd == NULL || cwd == NULL) {
        LOG_ERROR("%s", "Can't compile code, no cwd or base command was provided!");
        return -1;
    }

    usize cwd_len = strlen(cwd);
    char path_buf[PATH_MAX] = { 0 };

    DynStrArr *target = new_str_vec();
    if (target == NULL) { return -1; }

    i32 prepared_dest = prepare_build(path_buf, sizeof(path_buf), cwd);
    memcpy(path_buf, cwd, cwd_len);
    path_buf[cwd_len] = '\0';

    join_path(path_buf, "src");
    LOG_DEBUG("path_buf: %s", path_buf);

    i32 files_gathered = gather_source_files(target, path_buf, language);
    if (files_gathered != 0 || prepared_dest != 0) {
        free_str_vec(target);
        return -1;
    }

    compile_project(target, base_cmd, num_jobs, cwd, obj_len);
    free_str_vec(target);
    (void)num_jobs;

    return 0;
}


char* finish_compiler_command(const char *cmd, const char *src, const char *dest) {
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


    snprintf(final_command, final_size, "%s %s %s %s%s", cmd, COMPILE_FLAG, src, OBJECT_FLAG, dest);
    return final_command;
}

void fill_compile_args(CompileArgs *args, mutex *mut, u16 thread_id, atomic_u16 *running) {
    args->lock = mut;
    args->thread_id = thread_id;
    args->running = running;
}
