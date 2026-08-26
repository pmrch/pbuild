#ifndef _MSC_VER
    #define _POSIX_C_SOURCE 200809L
#endif

#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#include "deps.h"
#include "flags.h"
#include "utils.h"
#include "config.h"
#include "parser.h"
#include "log.h"

#undef strchr
#undef strrchr
#undef strstr

#ifdef _MSC_VER


#else
#include <dirent.h>
#include <errno.h>

static bool is_mimalloc_available_unix(const CompilerOptions opts) {
    if (opts.mimalloc_lib_path == NULL || *opts.mimalloc_lib_path == '\0') {
        LOG_ERROR("%s", "Cannot check the presence of mimalloc, lib path provided was NULL!");
        return false;
    }

    DIR *dir = opendir(opts.mimalloc_lib_path);
    if (dir == NULL) {
        LOG_ERROR("Failed to open mimalloc library directory at <%s>!", opts.mimalloc_lib_path);
        return false;
    }

    struct dirent *entry = NULL;
    errno = 0;

    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            LOG_DEBUG("Skipping reading <%s>", entry->d_name);
            continue;
        }

        if (strchr(entry->d_name, '.') == NULL) {
            //LOG_DEBUG("Directory <%s/%s> had no basename or extension", opts->mimalloc_lib_path, entry->d_name);
            continue;
        }

        bool has_mimalloc = strstr(entry->d_name, "mimalloc") != NULL;
        const char *dyn_ext = strstr(entry->d_name, ".so");
        const char *static_ext = strstr(entry->d_name, ".a");

        if (dyn_ext != NULL) { dyn_ext += 3; }
        bool is_lib = (opts.linker_mode_set && opts.linker_mode == Static) 
            ? dyn_ext != NULL && (*dyn_ext == '\0' || *dyn_ext == '.')
            : static_ext != NULL;

        if (has_mimalloc && is_lib) {
            closedir(dir);
            return true;
        }
    }

    if (entry == NULL && errno != 0) {
        LOG_ERROR("An error occured reading the directory <%s>", opts.mimalloc_lib_path);
        closedir(dir);
        return false;
    }

    closedir(dir);
    return true;
}

static bool is_system_mimalloc_available_unix(const CompilerOptions opts, const CompilerConfig cfg, char *restrict flag, const usize flag_size) {
    char *compiler = get_compiler(opts, cfg);

    if (compiler == NULL) {
        LOG_ERROR("%s", "Can't detect system mimalloc due to missing compiler!");
        return false;
    }

    bool return_code = false;
    bool pkgconf_works = system("pkg-config --version > /dev/null 2>&1") == 0;
    if (!pkgconf_works) { 
        free(compiler);
        return false; 
    }

    FILE *stream = NULL;
    char buffer[64] = { 0 };
    char str_buf[256] = { 0 };

    stream = popen("pkg-config --libs --cflags mimalloc 2>/dev/null", "r");
    if (stream != NULL) {
        while (fgets(buffer, sizeof(buffer), stream) != NULL) {
            if (str_buf[0] == 0) {
                snprintf(str_buf, sizeof(str_buf), "%s", buffer);
                str_buf[strlen(str_buf) - 1] = '\0';
                LOG_DEBUG("Read the following from pkg-config: %s", str_buf);

                return_code = true;
                break;
            }
        }

        pclose(stream);
    }

    free(compiler);
    if (return_code) { snprintf(flag, flag_size, "%s", str_buf);}
    return return_code;
}

#endif
