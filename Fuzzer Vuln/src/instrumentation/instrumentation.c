// instrumentation.c
#include "instrumentation.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>

uint8_t *__afl_area_ptr = NULL;
uint32_t __afl_prev_loc = 0;

static HANDLE map_handle = NULL;

static int map_view(void)
{
    __afl_area_ptr = (uint8_t *)MapViewOfFile(map_handle, FILE_MAP_ALL_ACCESS, 0, 0, FUZZ_MAP_SIZE);
    if (!__afl_area_ptr)
    {
        CloseHandle(map_handle);
        map_handle = NULL;
        return 0;
    }
    return 1;
}

int create_coverage_map(void)
{
    char name[64];

    if (__afl_area_ptr)
        return 1;

    snprintf(name, sizeof(name), "Local\\FuzzerVuln_%lu", (unsigned long)GetCurrentProcessId());
    map_handle = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, FUZZ_MAP_SIZE, name);
    if (!map_handle || !map_view())
        return 0;

    return SetEnvironmentVariableA(FUZZ_SHM_ENV, name) != 0;
}

void reset_coverage_map(void)
{
    if (__afl_area_ptr)
        memset(__afl_area_ptr, 0, FUZZ_MAP_SIZE);
}

void init_instrumentation(void)
{
    char name[64];
    DWORD len;

    if (__afl_area_ptr)
        return;

    len = GetEnvironmentVariableA(FUZZ_SHM_ENV, name, sizeof(name));
    if (len == 0 || len >= sizeof(name))
        return; // Not running under the fuzzer

    map_handle = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
    if (map_handle)
        map_view();
}

void instrument_basic_block(uint32_t cur_loc)
{
    uint32_t idx;

    if (!__afl_area_ptr)
        return;

    idx = ((__afl_prev_loc >> 1) ^ cur_loc) & (FUZZ_MAP_SIZE - 1);
    __afl_prev_loc = cur_loc;

    if (__afl_area_ptr[idx] < 255)
        __afl_area_ptr[idx]++;
}

#ifdef __GNUC__
// Automatic instrumentation: GCC calls this function at every basic block of
// code compiled with -fsanitize-coverage=trace-pc.
extern IMAGE_DOS_HEADER __ImageBase;

__attribute__((constructor)) static void auto_init(void)
{
    init_instrumentation();
}

void __sanitizer_cov_trace_pc(void)
{
    // Relative to the image base, so ASLR does not change the block id.
    uint32_t pc = (uint32_t)((uintptr_t)__builtin_return_address(0) - (uintptr_t)&__ImageBase);
    instrument_basic_block((pc >> 4) ^ (pc << 8));
}
#endif
