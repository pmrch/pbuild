/*  
 * We do not wish to unnecessarily pollute what gets compiled
 * and also we want to have clangd ignore this code on incompatible platform
*/

#ifdef _MSC_VER
#include "build.h"

void *compile_one(void *const args)  {
    if (args == NULL) {
        perror("Cannot compile file, no args were provided");
        return NULL;
    }

    CompileArgs const *arguments = (CompileArgs const *)args;
    SplitString *argv = split(arguments->final_cmd, ' ');
    if (argv == NULL) { 
        perror("Failed to split argv!");
        return NULL;
    }

    SECURITY_ATTRIBUTES saAttr = { 
        .nLength=sizeof(SECURITY_ATTRIBUTES), 
        .lpSecurityDescriptor=NULL, 
        .bInheritHandle=true 
    };

    // Set up pipe/file handles for STDOUT redirection
    HANDLE hChildStdOutRead = NULL;
    HANDLE hChildStdOutWrite = NULL;

    // Set up pipe/file handles for STDERR redirection
    //HANDLE hChildStdErrRead = NULL;
    HANDLE hChildStdErrWrite = NULL;

    if (!CreatePipe(&hChildStdOutRead, &hChildStdOutWrite, &saAttr, 0)) {
        return NULL;
    }

    // Ensure handle is not inherited by child
    SetHandleInformation(hChildStdOutRead, HANDLE_FLAG_INHERIT, 0);

    // Configure startup information, aka file actions
    STARTUPINFOW si = {
        .cb=sizeof(STARTUPINFOW),
        .hStdOutput=hChildStdOutWrite,
        .hStdError=hChildStdErrWrite,
        .hStdInput=GetStdHandle(STD_INPUT_HANDLE),
    };

    si.dwFlags |= STARTF_USESTDHANDLES;
    //PROCESS_INFORMATION pi = { 0 };

    // Spawn the process
    //BOOL success = CreateProcessW()

    return NULL;
}

i32 compile_project(DynStrArr *src_files, const char *cmd, usize num_jobs, const char *cwd) {
    (void)src_files;
    (void)cmd;
    (void)num_jobs;
    (void)cwd;

    return 0;
}
#endif
