#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <errno.h>

#include "path.h"
#include "log.h"
#include "utils.h"

// Static function definitions
static bool is_file(struct dirent *entry, const char *path) {
    if (entry == NULL) {
        LOG_WARN("%s", "Failed to check file-ness, entry was NULL!");
        return false;
    }

    struct stat st;
    if (entry->d_type == DT_UNKNOWN) {
        i32 result = stat(path, &st);
        if (result != 0) { return false; }
    }

    if (entry->d_type == DT_REG) { return true; }
    return S_ISREG(st.st_mode);
}

static bool is_dir(struct dirent *entry, const char *path) {
    if (entry == NULL) {
        LOG_WARN("%s", "Failed to check file-ness, entry was NULL!");
        return false;
    }

    struct stat st;
    if (entry->d_type == DT_UNKNOWN) {
        i32 result = stat(path, &st);
        if (result != 0) { return false; }
    }

    if (entry->d_type == DT_DIR) { return true; }
    return S_ISDIR(st.st_mode);
}

static bool is_win_src(const char *path) {
    bool filename_win = strstr(path, "_win") != NULL || strstr(path,"_msvc") != NULL;
    bool is_win_dir = false;

    SplitString *ss = split(path, PATH_SEP[0]);
    if (ss == NULL) { return false; }

    for (usize i = 0; i < ss->num_split; i++) {
        bool windir = strstr(ss->strings[i], "win") != NULL;
        bool win32dir = strstr(ss->strings[i], "win32") != NULL;
        bool msvcdir = strstr(ss->strings[i], "msvc") != NULL;

        if (win32dir || windir || msvcdir) {
            is_win_dir = true;
            break;
        }
    }

    if (filename_win || is_win_dir) { return true; }
    return false;
}

// Returned buffer is malloc()'d by getcwd(), so caller must free() it
char* get_cwd(void) {
    char *buffer = (char*)malloc(PATH_MAX);
    if (buffer == NULL || getcwd(buffer, PATH_MAX) == NULL) {
        LOG_ERROR("%s", "Failed to get current working directory!");
        return NULL;
    }

    return buffer;
}

bool is_path_valid(const char *path) {
    if (path == NULL || *path == '\0') {
        LOG_ERROR("%s" , "NULL path or empty string was provided, can't validate");
        return false;
    }

    if (path[0] != '/') { 
        LOG_ERROR("Path <%s> didn't start with /", path);
        return false; 
    }

    const char *ptr = path;
    usize num_slashes = 0;
    usize dir_depth = 0;

    bool currently_in_dir = false;
    while (*ptr != '\0') {
        if (*ptr == '/') {
            currently_in_dir = false;
            ++num_slashes;
        }

        if (*ptr != '/' && !currently_in_dir) {
            currently_in_dir = true;
            ++dir_depth;
        }

        ++ptr;
    }

    // First condition is technically impossible, but it won't hurt
    if ((dir_depth > num_slashes) || dir_depth == 0) {
        return false;
    }

    return true;
}

bool path_exists(const char *path) {
    DIR *dir = opendir(path);
    if (dir == NULL) { return false; }

    closedir(dir);
    return true;
}

i32 gather_files(DynStrArr *target, const char *srcdir, Lang language) {
    if (target == NULL || target->data == NULL) {
        LOG_ERROR("%s", "Couldn't gather files, one of the provided arguments was NULL or empty!");
        return -1;
    }

    DIR *dir = opendir(srcdir);
    if (dir == NULL) {
        LOG_ERROR("Couldn't open the directory at <%s>. Reason: %s", srcdir, strerror(errno));
        return -1;
    }

    usize src_len = strlen(srcdir);
    DynStrArr *filevec = new_str_vec();
    if (filevec == NULL) { 
        closedir(dir);
        return -1; 
    }

    struct dirent *entry = NULL;
    char path[PATH_MAX] = { 0 };

    LOG_DEBUG("Gathering files in %s", srcdir);
    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            //LOG_DEBUG("Skipping reading <%s>", entry->d_name);
            continue;
        }

        memcpy(path, srcdir, src_len);
        path[src_len] = '\0';

        join_path(path, entry->d_name);
        if (is_dir(entry, srcdir)) {
            str_vec_push(filevec, path);
            continue;
        }

        bool ends_correctly = language == C ? endswith(entry->d_name, ".c")
            : endswith(entry->d_name, ".cc") || endswith(entry->d_name, ".cpp") || endswith(entry->d_name, ".cxx");

        if (is_file(entry, srcdir) && ends_correctly && !is_win_src(path)) {
            str_vec_push(target, path);
            continue;
        }
    }

    closedir(dir);
    dir = NULL;

    for (usize i = 0; i < filevec->len; i++) { 
        if (gather_files(target, filevec->data[i], language) != 0) {
            LOG_ERROR("Recursive search in %s failed", filevec->data[i]);
        }
    }

    free_str_vec(filevec);
    return 0;
}

i32 create_directory(const char *path) {
    if (path == NULL) {
        LOG_ERROR("%s", "Failed to create directory, directory string was NULL!");
        return -1;
    }

    errno = 0;
    i32 result = mkdir(path, 0755);
    if (result != 0 && errno != EEXIST) {
        LOG_ERROR("Failed to create directory <%s>! Reason: %s", path, strerror(errno));
        return -1;
    }

    return 0;
}
