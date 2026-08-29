#ifndef _MSC_VER
#include <strings.h>

#endif

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <stdlib.h>

#include "utils.h"
#include "log.h"

#undef strchr

SplitString* split(const char *str, i32 chr) {
    if (str == NULL) {
        LOG_ERROR("%s", "Cannot split string, provided NULL!");
        return NULL;
    }

    SplitString *ss = (SplitString*)malloc(sizeof(SplitString));
    if (ss == NULL) {
        LOG_ERROR("%s", "Failed to allocate memory for string split destination!");
        return NULL;
    }

    ss->strings = (char**)malloc(sizeof(char*) * (strlen(str) + 2));
    if (ss->strings == NULL) {
        LOG_ERROR("%s", "Failed to allocate string array within SplitString");
        free(ss);
        return NULL;
    }

    ss->num_split = 0;
    const char *ptr = str;

    while (*ptr != '\0') {
        // Gets the first occurance of the delimiter in the string
        // For example in <libsobium.so.2.1>, points at first dot, leaves <.so.2.1>
        // here pointer delim is <libsobium> away from the start
        const char *delim = strchr(ptr, chr); 
        if (delim == NULL) {
            ss->strings[ss->num_split++] = strdup_cross(ptr);
            break;
        }

        usize token_len = (usize)(delim - ptr);
        char *token = (char*)malloc(token_len + 1);

        if (token == NULL) {
            LOG_ERROR("%s", "Failed to allocate memory for the base filename!");
            FREE_ALL(TO_FREE(ss, free_split), TO_DFREE(ss));
            return NULL;
        }

        memcpy(token, ptr, token_len);
        token[token_len] = '\0';

        ss->strings[ss->num_split++] = token;
        ptr = (delim + 1);
    }

    ss->strings[ss->num_split] = NULL;
    return ss;
}

char *strdup_cross(const char *str) {
    #ifdef _MSC_VER
    return _strdup(str);

    #else
    return strdup(str);

    #endif
}

char** clone_string_array_mutable(const char **arr, usize num_elem) {
    char **mutable_arr = (char**)malloc((num_elem + 1) * sizeof(char*));
    if (mutable_arr == NULL) {
        LOG_ERROR("%s", "Failed to allocate memory for the copy of the array!");
        return NULL;
    }

    for (usize i = 0; i < num_elem; i++) {
        mutable_arr[i] = strdup_cross(arr[i]);
    }

    mutable_arr[num_elem] = NULL;
    return mutable_arr;
}

FILE* fopen_cross(const char *restrict path, const char *restrict mode) {
    #ifdef _MSC_VER
    FILE *file;
    errno_t result = fopen_s(&file, path, mode);
    return result == 0 ? file : NULL;

    #else
    return fopen(path, mode);
    #endif
}


i32 strcasecmp_cross(const char *restrict s1, const char *restrict s2) {
    #ifdef _MSC_VER
    return _stricmp(s1, s2);

    #else
    return strcasecmp(s1, s2);

    #endif
}

i32 strncasecmp_cross(const char *restrict s1, const char *restrict s2, const usize char_count) {
    #ifdef _MSC_VER
    return _strnicmp(s1, s2, char_count);

    #else
    return strncasecmp(s1, s2, char_count);

    #endif
}

i32 strcat_cross(char *restrict dest, usize dest_size, const char *restrict src) {
    if (dest == NULL || src == NULL) {
        LOG_ERROR("%s", "Can't concatenate strings, source or destination was NULL!");
        return -1;
    }

    #ifdef _MSC_VER
    errno_t result = strcat_s(dest, dest_size, src);
    return (i32)result;

    #else
    const usize final_size = strlen(dest) + strlen(src) + 1;
    if (final_size > dest_size) {
        LOG_ERROR("Target buffer was too small for string catenation (%zu bytes < %zu bytes)", dest_size, final_size);
        return -1;
    }

    strcat(dest, src);
    return 0;

    #endif
}

static void write_file_create_command(char *restrict buf, usize dest_size, const char *restrict str) {
    #ifdef _MSC_VER
        snprintf(buf, dest_size, "echo int main(void) { return 0; } > %s", str);
    #else
        snprintf(buf, dest_size, "echo \"int main(void) { return 0; }\" > %s", str);
    #endif
}

i32 create_test_file(void) {
    const char* const* ptr = (const char* const[]){ "test.c", "test.cpp", NULL };

    u32 good = 0;
    char buf[100] = { 0 };

    while (*ptr != NULL) {
        FILE *f = fopen_cross(*ptr, "w");

        if (f != NULL) {
            fprintf(f, "int main(void) { return 0; }\n");
            fclose(f);
            ++good;
        } else {
            write_file_create_command(buf, sizeof(buf), *ptr);
            if (system(buf) == 0) { ++good; }
        }

        ++ptr;
    }

    return good == 2 ? 0 : -1;
}

i32 free_all_no_vargs(ToFree objects[], const usize count) {
    for (usize i = 0; i < count; i++) {
        ToFree obj = objects[i];
        Destructor func = obj.func != NULL ? obj.func : free;

        if (obj.obj == NULL) { continue; }
        LOG_VERBOSE("Freeing pointer for <%s> at <%p>", obj.name, (void*)obj.obj);
        func(obj.obj);
    }

    return 0;
}

bool contains_str(const char **str_arr, const usize num_elem, const char *str) {
    if (str_arr == NULL || str == NULL || *str == '\0') { return false; }

    for (usize i = 0; i < num_elem; i++) {
        if (*str_arr[i] != '\0' && strcmp(str_arr[i], str) == 0) {
            return true;
        }
    }

    return false;
}

bool contains_str_len(const char **str_arr, const usize num_elem, const char *str, const usize len) {
    if (str_arr == NULL || str == NULL || *str == '\0') { return false; }

    for (usize i = 0; i < num_elem; i++) {
        if (*str_arr[i] != '\0' && strncmp(str_arr[i], str, len) == 0) {
            return true;
        }
    }

    return false;
}

bool contains_raw(const void **src, const usize num_elem, const void *target, const usize len/*, const char *f*/) {
    if (src == NULL || target == NULL || *(const char*)(target) == '\0') { return false; }

    for (usize i = 0; i < num_elem; i++) {
        if (src[i] == NULL) { break; }
        usize i_len = strlen((const char *)src[i]);
        usize real_len = len <= i_len ? len : i_len;

        if ((*(const char *)src[i] != '\0') && memcmp(src[i], target, real_len) == 0) {
            return true;
        }
    }

    return false;
}

bool endswith(const char *const str, const char *const end) {
    if (str == NULL || end == NULL) {
        LOG_ERROR("%s", "Cannot check string ending, NULL was provided!");
        return false;
    }

    if (*str == '\0' || *end == '\0') {
        LOG_ERROR("%s", "Cannot check string ending, either of them was empty!");
        return false;
    }

    usize len = strlen(str);
    usize end_len = strlen(end);

    if (len == end_len) { return strcmp(str, end) == 0; }
    if (end_len > len) { 
        LOG_ERROR("%s", "Cannot check string ending, ending was longer than the string");
        return false; 
    }

    const char* ptr = str;
    ptr += ((len - 1) - (end_len - 1));

    //printf("Comparing \"%s\" and \"%s\"\n", ptr, end);
    for (u32 i = 0; i < end_len; i++) {
        if (*ptr != end[i]) { return false; }
        ++ptr;
    }

    return true;
}

void free_split(SplitString* ss) {
    LOG_DEBUG("%s", "Freeing a SplitString");
    LOG_VERBOSE("Freeing a SplitString pointer at <%p>", (void*)ss);
    if (ss == NULL) { return; }

    if (ss->strings != NULL && ss->num_split > 0) {
        for (usize i = 0; i < ss->num_split; i++) {
            //LOG_VERBOSE("Freeing the %zu. string in SplitString", i);
            free(ss->strings[i]);
        }

        LOG_DEBUG("%s", "Freed all strings from SplitString");
        ss->num_split = 0;
    }

    LOG_VERBOSE("Freeing string array of SplitString at <%p>", (void*)ss->strings);
    free(ss->strings);
    //LOG_DEBUG("%s", "Freed string array of SplitString");

    LOG_VERBOSE("Freeing SplitString at <%p>", (void*)ss);
    free(ss);
    //LOG_DEBUG("%s", "Freed split string successfully!");
}

// If a sequence of whitespace is found, they get reduced to a singular whitespace
void normalize_whitespaces(char *restrict s) {
    if (s == NULL || *s == '\0') {
        LOG_WARN("%s", "Not normalizing whitespaces, passed NULL or empty string");
        return;
    }

    //LOG_DEBUG("Normalizing whitespaces for string <%s>", s);
    char *read_ptr  = s;
    char *write_ptr = s;
    u8   found_whitespace = 0;

    while (*read_ptr != '\0') {
        if (isspace(*read_ptr)) {
            if (++found_whitespace == 1) {
                *write_ptr++ = ' ';
            }
        } else {
            *write_ptr++ = *read_ptr;
            found_whitespace = 0;
        }

        ++read_ptr;
    }

    *write_ptr = '\0';
}

void to_lowercase(char *restrict str) {
    if (str == NULL || *str == '\0') {
        LOG_WARN("%s", "Cannot convert string to lowercase, NULL or empty string was passed");
        return;
    }

    while (*str != '\0') {
        *str = (char)tolower((i32)*str);
        ++str;
    }
}

void strip_quotes(char *restrict str) {
    if (str == NULL || *str == '\0') {
        LOG_WARN("%s", "Not removing double quotes, passed NULL or empty string");
        return;
    }

    char *read_ptr  = str;
    char *write_ptr = str;

    while (*read_ptr != '\0') {
        if (!(*read_ptr == '"' || *read_ptr == '\'')) {
            *write_ptr++ = *read_ptr;
        }

        ++read_ptr;
    }

    *write_ptr = '\0';
}

void free_mutable_cloned_string_array(char **arr) {
    char **p = arr;
    while (*p != NULL) { free(*p++); }
    free(arr);
}

void cleanup_test() {
    const char* const* ptr = (const char* const[]){ "test", "test.exe", "test.cpp", "test.c", "test.o", NULL };
    while (*ptr != NULL) { remove(*ptr++); }
}
