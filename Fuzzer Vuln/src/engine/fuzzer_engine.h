// fuzzer_engine.h
#ifndef FUZZER_ENGINE_H
#define FUZZER_ENGINE_H

#include "config.h"
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class InputScheduler;
class CoverageCollector;
class CrashDetector;
class MutatorAPI;
class UI;

class FuzzerEngine
{
public:
    // Throws if the configuration cannot be used (e.g. target not found).
    explicit FuzzerEngine(const FuzzerConfig &config);
    ~FuzzerEngine();

    // Fuzzes until stop() is called or a configured limit is reached.
    void run();

    // Can be called from any thread; also interrupts a running target.
    void stop();

    long long get_total_execs() const { return total_execs_; }
    int get_crash_count() const;
    int get_hang_count() const;
    int get_coverage_count() const;
    int get_corpus_size() const;
    uint32_t get_seed() const { return config_.seed; }

private:
    FuzzerConfig config_;
    std::string input_file_;
    void *stop_event_ = nullptr;
    void *null_device_ = nullptr;
    std::unique_ptr<InputScheduler> scheduler_;
    std::unique_ptr<CoverageCollector> coverage_;
    std::unique_ptr<CrashDetector> crash_detector_;
    std::unique_ptr<MutatorAPI> mutators_;
    std::unique_ptr<UI> ui_;

    std::atomic<bool> stopping_{false};
    std::atomic<long long> total_execs_{0};
    int execs_per_sec_ = 0;
    long long window_execs_ = 0;
    std::chrono::steady_clock::time_point window_start_;

    enum class RunStatus
    {
        Finished,
        TimedOut,
        Stopped
    };

    void fuzz_one(const std::vector<uint8_t> &input, bool is_seed);
    RunStatus execute_target(const std::vector<uint8_t> &input, uint32_t &exit_code);
    void write_target_input(const std::vector<uint8_t> &input);
    void update_ui(bool force);
    bool limit_reached() const;
};

#endif
