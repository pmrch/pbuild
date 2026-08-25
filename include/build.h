#ifndef BUILD_H
#define BUILD_H

// General shared imports
#include "thread.h"
#include "utils.h"

typedef struct {
    mutex *lock;
    char  *final_cmd;
    char  *stdout_;
    char  *stderr_;
    u16    thread_id;
} CompileArgs;

char *finish_compiler_command(const char *cmd, const char *src, const char *dest);
int   compile_code(const char *base_cmd, const char *cwd, const usize num_jobs);

void *compile_one(void *const args);
void  fill_compile_args(CompileArgs *args, mutex *mut, u16 thread_id);

#endif
