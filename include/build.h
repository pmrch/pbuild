#ifndef BUILD_H
#define BUILD_H

// General shared imports
#include "thread.h"
#include "utils.h"

#ifdef _MSC_VER
#define COMPILE_FLAG "/c"
#define OBJECT_FLAG "/Fo:"

#else
#define COMPILE_FLAG "-c"
#define OBJECT_FLAG "-o "

#endif

typedef struct {
    mutex *lock;
    char  *final_cmd;
    char  *stdout_;
    char  *stderr_;
    u16    thread_id;
} CompileArgs;

// clang-format off
char *finish_compiler_command(const char *cmd, const char *src, const char *dest);

i32 compile_project(DynStrArr *src_files, const char *cmd, usize num_jobs, const char *cwd);
void* compile_one(void *const args);
// clang-format on

int  compile_code(const char *base_cmd, const char *cwd, const usize num_jobs);
void fill_compile_args(CompileArgs *args, mutex *mut, u16 thread_id);

#endif
