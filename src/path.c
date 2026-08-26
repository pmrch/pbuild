// Common imports
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "log.h"
#include "path.h"
#include "utils.h"

#ifdef _MSC_VER
    #define PATH_SEP "\\"
    #define OBJ_EXT ".obj"
#else
    #define PATH_SEP "/"
    #define OBJ_EXT ".o"
#endif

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

static bool IsPathValidWin(const char *path) {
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
    usize numBackslashes = 0;
    usize dirDepth = 0;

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
    dirDepth--;

    if ((dirDepth > numBackslashes) || dirDepth == 0) {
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

    if (CreateDirectoryW(pth, NULL)) { return 0; }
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
        return false;
    }

    if (!(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        LOG_WARN("Provided path <%s> was not a directory!", path);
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

#else

#include <errno.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>

// Returned buffer is malloc()'d by getcwd(), so caller must free() it
static char* get_cwd_unix(void) {
    char *buffer = (char*)malloc(PATH_MAX);
    if (buffer == NULL || getcwd(buffer, PATH_MAX) == NULL) {
        LOG_ERROR("%s", "Failed to get current working directory!");
        return NULL;
    }

    return buffer;
}

static bool is_path_valid_unix(const char *path) {
    if (path[0] != '/') { return false; }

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

static bool path_exists_unix(const char *path) {
    DIR *dir = opendir(path);
    if (dir == NULL) { return false; }

    closedir(dir);
    return true;
}

static bool is_file_unix(struct dirent *entry, const char *path) {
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

static bool is_dir_unix(struct dirent *entry, const char *path) {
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

static i32 gather_files_unix(DynStrArr *target, const char *srcdir) {
    DIR *dir = opendir(srcdir);
    if (dir == NULL) {
        LOG_ERROR("Couldn't open the directory at <%s>", srcdir);
        return -1;
    }

    DynStrArr *filevec = new_str_vec();
    if (filevec == NULL) { return -1; }

    struct dirent *entry = NULL;
    char path[PATH_MAX] = { 0 };

    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            //LOG_DEBUG("Skipping reading <%s>", entry->d_name);
            continue;
        }

        snprintf(path, sizeof(path), "%s", srcdir);
        join_path(path, entry->d_name);    

        if (is_file_unix(entry, srcdir)) {
            str_vec_push(target, path);
            continue;
        }

        if (is_dir_unix(entry, srcdir)) {
            str_vec_push(filevec, path);
            continue;
        }
    }

    closedir(dir);
    dir = NULL;

    for (usize i = 0; i < filevec->len; i++) {
        gather_files_unix(target, filevec->data[i]);
    }

    free_str_vec(filevec);
    return 0;
}

#endif

// Returned buffer is malloc()'d by the platform's compatible getcwd(),
// so caller must free() it
char* get_cwd(void) {
    #ifdef _MSC_VER
    return GetCwdWin();

    #else
    return get_cwd_unix();

    #endif
}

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

i32 gather_source_files(DynStrArr *target, const char *srcdir) {
    if (srcdir == NULL) {
        LOG_ERROR("%s", "Source dir was NULL!");
        return -1;
    }

    if (!is_path_valid(srcdir) || !path_exists(srcdir)) { 
        LOG_DEBUG("%s", "Can't get number of files, source dir was invalid or missing");
        return -1; 
    }

    #ifndef _MSC_VER
    i32 gathered = gather_files_unix(target, srcdir);
    #else
    i32 gathered = gather_files_win(target, srcdir);
    #endif


    if (gathered != 0) { 
        LOG_ERROR("%s", "Failed to gather files!");
        return -1; 
    }

    return 0;
}

bool path_exists(const char* path) {
    #ifdef _MSC_VER
    return PathExistsWin(path);

    #else
    return path_exists_unix(path);

    #endif
}

bool is_path_valid(const char *path) {
    if (path == NULL || *path == '\0') {
        LOG_ERROR("%s" , "NULL path or empty string was provided, can't validate");
        return false;
    }

    #ifdef _MSC_VER
    return IsPathValidWin(path);

    #else
    return is_path_valid_unix(path);

    #endif
}

char* get_obj_name(char *const files_ptr, char *const builddir) {
    char tmp_buf[PATH_MAX / 2] = { 0 };
    char final_buf[PATH_MAX] = { 0 };
    usize bufsize = sizeof(tmp_buf);

    // Points to the start of the filename
    const char *srcfile = strrchr(files_ptr, (i32)'/');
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

    strcat_cross(path, PATH_MAX, PATH_SEP);
    strcat_cross(path, PATH_MAX, child);
}

i32 create_directory(const char *path) {
    if (path == NULL) {
        LOG_ERROR("%s", "Failed to create directory, directory string was NULL!");
        return -1;
    }

    #ifndef _MSC_VER
    return (mkdir(path, 0755) == 0 || errno == EEXIST) ? 0 : -1;

    #else
    return CreateDirectoryWin(path);

    #endif
}
