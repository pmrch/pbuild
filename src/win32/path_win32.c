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

i32 gather_files(DynStrArr *target, const char *srcdir) {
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
