// crash_detector.h
#ifndef CRASH_DETECTOR_H
#define CRASH_DETECTOR_H

#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

class CrashDetector
{
public:
    enum class Result
    {
        Ok,         // Ended by itself, with any exit code
        Crash,      // Ended by an unhandled exception
        CannotStart // Windows could not load the program (e.g. missing DLL)
    };

    explicit CrashDetector(const std::string &corpus_dir);

    static Result classify(uint32_t exit_code);
    static std::string describe(uint32_t exit_code);

    // Save the input if this failure, on this path, is new. Return true if saved.
    bool save_crash(const std::vector<uint8_t> &input, uint32_t exit_code, uint32_t path_signature);
    bool save_hang(const std::vector<uint8_t> &input, uint32_t path_signature);

    int get_crash_count() const { return static_cast<int>(crashes_.size()); }
    int get_hang_count() const { return static_cast<int>(hangs_.size()); }

private:
    std::string corpus_dir_;
    std::set<std::pair<uint32_t, uint32_t>> crashes_;
    std::set<uint32_t> hangs_;
};

#endif
