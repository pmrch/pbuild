// Common imports
#include <stdio.h>
#include <string.h>

#include "log.h"
#include "path.h"
#include "utils.h"

#undef strchr
#undef strrchr

// Support both Windows and Linux
#ifdef _MSC_VER
#define WIN32_LEAN_AND_MEAN

#include <Windows.h>
#include <direct.h>
#include <ctype.h>

// Returned buffer is malloc()'d by _getcwd(), so caller must free() it
static char* GetCwdWin(void) {
    char buf[PATH_MAX] = { 0 };
    
    if (GetCurrentDirectory(sizeof(buf), buf) == 0) {
        LOG_ERROR("%s", "Failed to get current working directory!");
        return NULL;
    }

    return strdup_cross(buf);
}

static bool IsPathValidWin(const char *const path) {
    if (path == NULL || *path == '\0') {
        LOG_DEBUG("%s", "NULL path was provided!");
        return false;
    }

    bool startsCorrectly = isalpha((int)(path[0])) && path[1] == ':' && path[2] == '\\';
    if (!startsCorrectly) {
        LOG_DEBUG("Path doesn't start correctly <%s>!", path);
        return false;
    }

    const char *ptr = path;
    u8 numBackslashes = 0;
    u8 dirDepth = 0;

    bool isInDir = false;
    while (*ptr != '\0') {
        if (*ptr == '\\') {
            isInDir = false;
            ++numBackslashes;
        }

        if (*ptr != '\\' && !isInDir) {
            isInDir = true;
            ++dirDepth;
        }

        ++ptr;
    }

    // Decrement to exclude the first member, e.g. "D:\"
    if (dirDepth == 0 || (--dirDepth > numBackslashes)) {
        LOG_ERROR("Number of backslashes and dir depth were incorrect! dirDepth: %zu | numBackslashes: %zu", dirDepth, numBackslashes);
        return false;
    }

    return true;
}

static i32 CreateDirectoryWin(const char *path) {
    wchar_t *pth = Utf8ToWChar(path);
    if (pth == NULL) {
        LOG_ERROR("%s", "Failed to create directory due to failure in UTF8->UTF16 conversion!");
        return -1;
    }

    if (CreateDirectoryW(pth, NULL)) { 
        return FREE_ALL(TO_DFREE(pth)); 
    }

    free(pth);
    DWORD err = GetLastError();

    if (err == ERROR_ALREADY_EXISTS) { return 0; }
    if (err == ERROR_PATH_NOT_FOUND) { return -1; }

    return -1;
}

static bool PathExistsWin(const char *path) {
    wchar_t *pth = Utf8ToWChar(path);
    if (pth == NULL) {
        LOG_ERROR("%s", "Failed to check if directory exists due to failure in UTF8->UTF16 conversion!");
        return false;
    }

    DWORD attrs = GetFileAttributesW(pth);
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        LOG_DEBUG("Directory at <%s> not found", path);
        free(pth);
        return false;
    }

    if (!(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        LOG_WARN("Provided path <%s> was not a directory!", path);
        free(pth);
        return false;
    }

    free(pth);
    return true;
}

static i32 gather_files_win(DynStrArr *target, const char *srcdir) {
    (void)target;
    DynStrArr *filevec = new_str_vec();
    if (filevec == NULL) { return -1; }

    wchar_t *pth = Utf8ToWChar(srcdir);
    if (pth == NULL) {  return -1; }

    WIN32_FIND_DATAW findData;
    //HANDLE dirHandle = FindFirstFileW(pth, &findData);
    wchar_t path[PATH_MAX] = { 0 };

    do {
        bool isRoot = wcscmp(findData.cFileName, L".") == 0; 
        bool isParent = wcscmp(findData.cFileName, L"..") == 0;
        if (isRoot || isParent) { continue; }

        wprintf(path, sizeof(path), "%s", pth);
        //join_path(char *restrict path, const char *restrict child)

        //bool 
    } while (0);

    return 0;
}
#endif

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

i32 gather_source_files(DynStrArr *target, const char *srcdir/*, const char *include_dir*/) {
    if (srcdir == NULL) {
        LOG_ERROR("%s", "Source dir was NULL!");
        return -1;
    }

    if (!is_path_valid(srcdir) || !path_exists(srcdir)) { 
        LOG_DEBUG("%s", "Can't get number of files, source dir was invalid or missing");
        return -1; 
    }

    i32 gathered = gather_files(target, srcdir/*, include_dir*/);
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
    const char *srcfile = strrchr(files_ptr, (i32)PATH_SEP[0]);
    if (srcfile == NULL) { return NULL; }
    const char *base_start = srcfile + 1;

    const char *ext = strchr(srcfile, '.');
    if (ext != NULL) {
        usize base_len = (usize)(ext - base_start);
        memcpy(tmp_buf, base_start, base_len);

        tmp_buf[base_len] = '\0';
        strcat_cross(tmp_buf, bufsize, OBJ_EXT);
    } else {
        memcpy(tmp_buf, base_start, strlen(base_start));
        tmp_buf[strlen(base_start)] = '\0';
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
