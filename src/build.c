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

i32 compile_code(const char *base_cmd, const char *cwd, const usize num_jobs) {
    if (base_cmd == NULL || cwd == NULL) {
        LOG_ERROR("%s", "Can't compile code, no cwd or base command was provided!");
        return -1;
    }

    usize cwd_len = strlen(cwd);
    char include_buf[PATH_MAX] = { 0 };
    char path_buf[PATH_MAX] = { 0 };

    DynStrArr *target = new_str_vec();
    if (target == NULL) { return -1; }

    i32 prepared_dest = prepare_build(path_buf, sizeof(path_buf), cwd);
    memcpy(path_buf, cwd, cwd_len);
    path_buf[cwd_len] = '\0';

    memcpy(include_buf, cwd, cwd_len);
    include_buf[cwd_len] = '\0';

    join_path(path_buf, "src");
    join_path(include_buf, "include");

    //LOG_DEBUG("path_buf: %s | include_buf: %s", path_buf, include_buf);
    i32 files_gathered = gather_source_files(target, path_buf/*, include_buf*/);
    if (files_gathered != 0 || prepared_dest != 0) {
        free_str_vec(target);
        return -1;
    }

    compile_project(target, base_cmd, num_jobs, cwd);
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

void fill_compile_args(CompileArgs *args, mutex *mut, u16 thread_id) {
    args->lock = mut;
    args->thread_id = thread_id;
}

bool is_win_src(const char *const path/*, const char *const include_path*/) {
    if (path == NULL || *path == '\0') { return false; }
    
    const char *last_sep = strrchr(path, (i32)PATH_SEP[0]);
    if (last_sep == NULL) {
        LOG_ERROR("%s", "Couldn't locate last path separator!");
        return false;
    }

    // Traverse past the slash immediately
    ++last_sep;

    // First get decide by file name
    SplitString *ss = split(path, PATH_SEP[0]);
    if (ss == NULL) { return false; }

    bool win32_dir = false;
    for (usize i = 0; i < ss->num_split - 1; i++) {
        if (memcmp(ss->strings[i], "win32", strlen(ss->strings[i])) == 0) {
            free_split(ss);
            return true;
        }
    }

    free_split(ss);
    bool win32_file = strstr(last_sep, "_win") != NULL || strstr(last_sep, "_msvc") != NULL;
    if (win32_file || win32_dir) {
        return true;
    }

    /* Broken ass useless piece of shit code, unusable
     * May never become usable, due to coplexity
     */

    /*
    // Check preprocessor
    #ifdef _MSC_VER
    ++win_qualifiers;
    #endif

    // Check headers
    char *headers[MAX_HEADERS] = { 0 };
    bool has_headers = has_msvc_headers(path, headers);

    char pathbuf[PATH_MAX] = { 0 };
    usize incl_len = strlen(include_path);

    LOG_DEBUG("include_path: %s", include_path);
    memcpy(pathbuf, include_path, incl_len);

    char **hptr = headers;
    usize counter = 0;

    if (!has_headers) {
        while (*hptr != NULL && ++counter < MAX_HEADERS) {
            const char *const str = *hptr;
            char *pptr = pathbuf;
            pptr += incl_len;

            join_path(pptr, str);
            if (has_msvc_headers(pathbuf, headers)) {
                LOG_WARN("ENTERED THE SUCCESS PATH WITH FILE %s!", pathbuf);
                has_headers = true;
                break;
            }

            memset(pptr, 0, strlen(str));
            ++hptr;
        }
    } else { has_headers = true; }

    if (has_headers) { ++win_qualifiers; }
    LOG_DEBUG("file: %s | has_headers? %d | And qualifiers? %u", path, has_headers, win_qualifiers);

    printf("Gathered the following headers for %s: ", path);
    while (*hptr != NULL) { printf("%s, ", *hptr++); }
    printf("\n");
    

    //LOG_INFO("%u constraints were proven true", win_qualifiers);
    return win_qualifiers >= 2 || has_headers;

    */

    return false;
}
