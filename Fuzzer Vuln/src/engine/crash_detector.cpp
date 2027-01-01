// crash_detector.cpp
#include "crash_detector.h"
#include "input_scheduler.h"
#include <cstdio>

// Windows reports an unhandled exception as the process exit code.
CrashDetector::Result CrashDetector::classify(uint32_t exit_code)
{
    switch (exit_code)
    {
    case 0xC0000135: // DLL not found
    case 0xC0000139: // Entry point not found in the DLL
    case 0xC000007B: // 32/64-bit mismatch
        return Result::CannotStart;
    case 0xC000013A: // Ctrl+C
        return Result::Ok;
    case 0x80000003: // Breakpoint
    case 0x40000015: // Fatal application exit
        return Result::Crash;
    }
    return (exit_code & 0xF0000000u) == 0xC0000000u ? Result::Crash : Result::Ok;
}

std::string CrashDetector::describe(uint32_t exit_code)
{
    switch (exit_code)
    {
    case 0xC0000005:
        return "access_violation";
    case 0xC0000094:
    case 0xC000008E:
        return "division_by_zero";
    case 0xC00000FD:
        return "stack_overflow";
    case 0xC000001D:
        return "invalid_instruction";
    case 0xC0000096:
        return "privileged_instruction";
    case 0xC0000374:
        return "heap_corruption";
    case 0xC0000409:
        return "abort_or_stack_overrun";
    case 0x80000003:
        return "breakpoint";
    }
    return "exception";
}

CrashDetector::CrashDetector(const std::string &corpus_dir) : corpus_dir_(corpus_dir) {}

bool CrashDetector::save_crash(const std::vector<uint8_t> &input, uint32_t exit_code, uint32_t path_signature)
{
    if (!crashes_.insert({exit_code, path_signature}).second)
        return false;
    char suffix[32];
    std::snprintf(suffix, sizeof(suffix), "_%08x_%08x", exit_code, path_signature);
    write_input_file(corpus_dir_ + "/crashes/crash_" + describe(exit_code) + suffix, input);
    return true;
}

bool CrashDetector::save_hang(const std::vector<uint8_t> &input, uint32_t path_signature)
{
    if (!hangs_.insert(path_signature).second)
        return false;
    char suffix[16];
    std::snprintf(suffix, sizeof(suffix), "_%08x", path_signature);
    write_input_file(corpus_dir_ + "/hangs/hang" + suffix, input);
    return true;
}
