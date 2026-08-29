/*  
 * We do not wish to unnecessarily pollute what gets compiled
 * and also we want to have clangd ignore this code on incompatible platform
*/

#ifdef _MSC_VER
#define WIN32_LEAN_AND_MEAN

#include <Windows.h>
#include <stdlib.h>
#include <fileapi.h>

#include "flags.h"
#include "path.h"
#include "deps.h"
#include "log.h"

bool is_mimalloc_available(const CompilerOptions opts) {
    if (opts.mimalloc_lib_path != NULL && *opts.mimalloc_lib_path != '\0') {
        WIN32_FIND_DATAA findData;
        HANDLE dirHandle = FindFirstFileA(opts.mimalloc_lib_path, &findData);

        // Previous step has already confirmed whether it is a valid directory, skipping here
        do {
            bool isRoot = strcmp(findData.cFileName, ".") == 0;
            bool isParent = strcmp(findData.cFileName, "..") == 0;
            if (isRoot || isParent) { continue; }

            char *ext = strrchr(findData.cFileName, '.');
            LOG_VERBOSE("Currently checking %s", findData.cFileName);
            if (ext == NULL) { continue; } else { ++ext; }

            bool hasMimalloc = strstr(findData.cFileName, "mimalloc") != NULL;
            bool isLibFile = strncmp(ext, "lib", 3) == 0 || strncmp(ext, "dll", 3) == 0;

            // If it starts with mimalloc and is a .lib or .dll, return true
            if (hasMimalloc && isLibFile) {
                char buf[PATH_MAX] = { 0 };
                snprintf(buf, sizeof(buf), "%s\\%s", opts.mimalloc_lib_path, findData.cFileName);

                FindClose(dirHandle);
                return true;
            }
        } while (FindNextFile(dirHandle, &findData) != 0);

        FindClose(dirHandle);
    }

    return false;
}

bool is_system_mimalloc_available(const CompilerOptions opts, const CompilerConfig cfg, char *restrict flag, const usize flag_size) {
    (void)flag;
    (void)flag_size;

    char *compiler = get_compiler(opts, cfg);
    if (compiler == NULL) {
        LOG_ERROR("%s", "Can't detect system mimalloc due to missing compiler!");
        return false;
    }

    char vcpkg_root[PATH_MAX] = { 0 };
    DWORD vcpkg_root_res = GetEnvironmentVariable("VCPKG_ROOT", vcpkg_root, sizeof(vcpkg_root));
    if (vcpkg_root_res == ERROR_ENVVAR_NOT_FOUND) {
        LOG_WARN("%s", "VCPKG_ROOT wasn't found in environment variables");
        return false;
    }

    i32 res = system("vcpkg --version > NUL 2>&1");
    if (res != 0) { LOG_WARN("%s", "vcpkg was not found on PATH"); return false; }

    system("vcpkg --version");
    return false;
}
#endif
