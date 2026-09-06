// Common imports
#include <stdio.h>
#include <string.h>

#include "log.h"
#include "path.h"
#include "utils.h"

#undef strchr
#undef strrchr

// Returned buffer is strdup()'d, caller must free() it
char* get_basename(char *abs_path) {
    if (abs_path == NULL) {
        LOG_ERROR("%s", "NULL was provided instead of a valid path when getting filename!");
        return NULL;
    }

    char *last_slash = strrchr(abs_path, (int)PATH_SEP[0]);
    if (last_slash == NULL) {
        last_slash = strrchr(abs_path, '\\'); // MinGW fallback
    }

    if (last_slash == NULL) {
        LOG_WARN("%s", "Returning path instead of filename, failed to extract it!");
    }

    return last_slash ? strdup_cross(++last_slash) : strdup_cross(abs_path);
}

i32 gather_source_files(DynStrArr *target, const char *srcdir, Lang language) {
    if (srcdir == NULL || *srcdir == '\0') {
        LOG_ERROR("%s", "Source dir was NULL or empty!");
        return -1;
    }

    if (!is_path_valid(srcdir) || !path_exists(srcdir)) { 
        LOG_DEBUG("%s", "Can't get number of files, source dir was invalid or missing");
        return -1; 
    }

    i32 gathered = gather_files(target, srcdir, language);
    if (gathered != 0) { 
        LOG_ERROR("%s", "Failed to gather files!");
        return -1; 
    }

    return 0;
}

char* get_obj_name(char *const files_ptr, char *const builddir) {
    char tmp_buf[PATH_MAX / 2] = { 0 };
    char final_buf[PATH_MAX] = { 0 };
    usize bufsize = sizeof(tmp_buf);

    // Points to the start of the filename
    const char *srcfile =  strrchr(files_ptr, (i32)PATH_SEP[0]);
    if (srcfile == NULL) { return NULL; }
    const char *base_start = srcfile + 1;

    const char *ext = strchr(srcfile, '.');
    if (ext != NULL) {
        usize base_len = (usize)(ext - base_start);
        memcpy(tmp_buf, base_start, base_len);

        tmp_buf[base_len] = '\0';
        strcat_cross(tmp_buf, bufsize, OBJ_EXT);
    } else {
        strcpy(tmp_buf, base_start); 
        strcat_cross(tmp_buf, bufsize, OBJ_EXT);
    }

    snprintf(final_buf, sizeof(final_buf), "%s", builddir);
    join_path(final_buf, tmp_buf);
    return strdup_cross(final_buf);
}

void join_path(char *restrict path, const char *restrict child) {
    if (path == NULL || child == NULL) { 
        LOG_ERROR("%s", "Couldn't join paths, parent and/or child dir was NULL");
        return; 
    }

    if (*child == '\0') {
        LOG_ERROR("%s", "Couldn't join paths, child dir was empty!");
        return; 
    }

    if (*path == '\0') { 
        if (child[0] != PATH_SEP[0]) { snprintf(path, PATH_MAX, "%c%s", PATH_SEP[0], child); }
        else { snprintf(path, PATH_MAX, "%s", child); }
        return; 
    }

    if (path[strlen(path) - 1] != PATH_SEP[0]) {
        strcat_cross(path, PATH_MAX, PATH_SEP);
    }

    strcat_cross(path, PATH_MAX, child);
}
