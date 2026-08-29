#ifdef _MSC_VER
#include <intrin.h>
#include <corecrt.h>
#include <stdbool.h>
#include <immintrin.h>

#include "utils.h"

static void cpuid(i32 leaf, i32 subleaf, i32 out[4]) {
    __cpuidex(out, leaf, subleaf);
}

static CpuFeatures get_supported_isa() {
    CpuFeatures f = {0};
    i32 cpuInfo[4];

    // Get Leaf 1
    cpuid(1, 0, cpuInfo);
    f.sse2 = (cpuInfo[3] & (1 << 26)) != 0;

    bool osxsave = (cpuInfo[2] & (1 << 27)) != 0;
    bool avx     = (cpuInfo[2] & (1 << 28)) != 0;
    if (!(osxsave && avx)) { return f; }

    // OS support check for AVX registers
    usize xcr0 = _xgetbv(0);
    bool ymm_enabled = (xcr0 & 0x6) == 0x6;
    if (!ymm_enabled) { return f; }

    f.avx = true;

    // Get Leaf 7
    cpuid(7, 0, cpuInfo);
    if (cpuInfo[1] & (1 << 5)) {
        f.avx2 = true;
    }

    bool zmm_enabled = (xcr0 & 0xE6) == 0xE6;
    if (zmm_enabled && (cpuInfo[1] & (1 << 16))) {
        f.avx512f = true;
    }

    return f;
}

const char* get_best_isa(void) {
    CpuFeatures f = get_supported_isa();

    if (f.avx512f) return "/arch:AVX512";
    if (f.avx2)    return "/arch:AVX2";
    if (f.avx)     return "/arch:AVX";
    if (f.sse2)    return "/arch:SSE2";
    return "";
}

wchar_t* Utf8ToWChar(const char *utf8Str) {
    if (utf8Str == NULL) {
        LOG_ERROR("%s", "Failed to convert to UTF16, passed in NULL!");
        return NULL;
    }

    i32 wideLen = MultiByteToWideChar(CP_UTF8, 0, utf8Str, -1, NULL, 0);
    if (wideLen == 0) {
        LOG_ERROR("%s", "Provided string was not valid UTF8!");
        return NULL;
    }

    wchar_t *wideStr = (wchar_t *)malloc((usize)wideLen * sizeof(wchar_t));
    if (wideStr == NULL) {
        LOG_ERROR("%s", "Failed to allocate memory for target UTF16 string buffer!");
        return NULL;
    }

    if (MultiByteToWideChar(CP_UTF8, 0, utf8Str, -1, wideStr, wideLen) == 0) {
        free(wideStr);
        LOG_ERROR("%s", "Failed to convert UTF8 to UTF16!");
        return NULL;
    }

    return wideStr;
}
#endif
