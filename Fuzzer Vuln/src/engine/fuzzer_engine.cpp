// fuzzer_engine.cpp
#include "fuzzer_engine.h"
#include "coverage_collector.h"
#include "crash_detector.h"
#include "input_scheduler.h"
#include "mutator_api.h"
#include "../instrumentation/instrumentation.h"
#include "../ui/gui_ui.h"
#include "../ui/text_ui.h"
#include <filesystem>
#include <fstream>
#include <random>
#include <stdexcept>
#include <windows.h>

namespace fs = std::filesystem;

static const int START_ATTEMPTS = 5;
static const int MINIMIZE_INTERVAL = 1000;

// Full path of the target, accepting a name without .exe or found in PATH.
static std::string find_target(const std::string &target)
{
    char path[MAX_PATH];
    DWORD size = SearchPathA(NULL, target.c_str(), ".exe", sizeof(path), path, NULL);
    if (target.empty() || size == 0 || size >= sizeof(path) || fs::is_directory(path))
        throw std::runtime_error("Target not found: " + target);
    return path;
}

FuzzerEngine::FuzzerEngine(const FuzzerConfig &config) : config_(config)
{
    if (config_.corpus_dir.empty())
        throw std::runtime_error("No corpus directory given");
    if (!config_.dry_run)
        config_.target = find_target(config_.target);
    if (config_.seed == 0)
        config_.seed = std::random_device{}() | 1u;

    fs::create_directories(config_.corpus_dir);
    config_.corpus_dir = fs::absolute(config_.corpus_dir).string();
    input_file_ = (fs::path(config_.corpus_dir) / (".cur_input_" + std::to_string(GetCurrentProcessId()))).string();

    if (!create_coverage_map())
        throw std::runtime_error("Cannot create the coverage shared memory");

    scheduler_ = std::make_unique<InputScheduler>(config_.corpus_dir);
    coverage_ = std::make_unique<CoverageCollector>();
    crash_detector_ = std::make_unique<CrashDetector>(config_.corpus_dir);
    mutators_ = std::make_unique<MutatorAPI>(config_.seed, config_.enable_dictionary, config_.dictionary_file);
    if (config_.use_gui)
        ui_ = std::make_unique<GuiUI>();
    else
        ui_ = std::make_unique<TextUI>();

    // A crashing target must not open the Windows error dialog (inherited)
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);

    SECURITY_ATTRIBUTES inherit = {sizeof(inherit), NULL, TRUE};
    null_device_ = CreateFileA("NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               &inherit, OPEN_EXISTING, 0, NULL);
    stop_event_ = CreateEventA(NULL, TRUE, FALSE, NULL);
}

FuzzerEngine::~FuzzerEngine()
{
    std::error_code ignored;
    fs::remove(input_file_, ignored);
    CloseHandle(null_device_);
    CloseHandle(stop_event_);
}

int FuzzerEngine::get_crash_count() const { return crash_detector_->get_crash_count(); }
int FuzzerEngine::get_hang_count() const { return crash_detector_->get_hang_count(); }
int FuzzerEngine::get_coverage_count() const { return coverage_->get_coverage_count(); }
int FuzzerEngine::get_corpus_size() const { return scheduler_->get_corpus_size(); }

void FuzzerEngine::stop()
{
    stopping_ = true;
    SetEvent(stop_event_);
}

bool FuzzerEngine::limit_reached() const
{
    return stopping_ || (config_.max_execs > 0 && total_execs_ >= config_.max_execs) ||
           (config_.stop_on_crash && crash_detector_->get_crash_count() > 0);
}

void FuzzerEngine::run()
{
    window_start_ = std::chrono::steady_clock::now();

    // First, the loaded inputs as they are
    std::vector<uint8_t> input, last_seed;
    while (!limit_reached() && scheduler_->next_pending(input))
    {
        last_seed = input;
        fuzz_one(input, true);
    }
    if (scheduler_->get_corpus_size() == 0) // Every seed crashes or hangs
        scheduler_->add_input(last_seed, {}, false);
    mutators_->set_corpus(scheduler_->get_corpus());

    while (!limit_reached())
    {
        // Alternates the systematic search with random mutations
        if (total_execs_ % 2 == 0 || !scheduler_->next_walk(input))
        {
            input = scheduler_->select();
            mutators_->apply_mutations(input);
        }
        fuzz_one(input, false);

        if (total_execs_ % MINIMIZE_INTERVAL == 0 && scheduler_->minimize() > 0)
            mutators_->set_corpus(scheduler_->get_corpus());
    }
    update_ui(true);
}

void FuzzerEngine::fuzz_one(const std::vector<uint8_t> &input, bool is_seed)
{
    if (config_.dry_run)
    {
        // Exercises the corpus and the mutators without running the target
        WaitForSingleObject(stop_event_, 10);
        if (is_seed)
            scheduler_->add_input(input, {}, false);
    }
    else
    {
        uint32_t exit_code = 0;
        reset_coverage_map();
        RunStatus status = execute_target(input, exit_code);
        if (status == RunStatus::Stopped)
            return;

        Features features = CoverageCollector::extract(__afl_area_ptr, FUZZ_MAP_SIZE);
        bool is_new = coverage_->merge(features);
        uint32_t path = CoverageCollector::signature(features);

        if (status == RunStatus::TimedOut)
            crash_detector_->save_hang(input, path);
        else if (CrashDetector::classify(exit_code) == CrashDetector::Result::CannotStart)
            throw std::runtime_error("The target cannot start: a required DLL is missing or incompatible. "
                                     "Run it by hand to see which one.");
        else if (CrashDetector::classify(exit_code) == CrashDetector::Result::Crash)
            crash_detector_->save_crash(input, exit_code, path);
        else if (is_new || is_seed)
        {
            scheduler_->add_input(input, features, !is_seed);
            mutators_->set_corpus(scheduler_->get_corpus());
        }
    }

    ++total_execs_;
    ++window_execs_;
    update_ui(false);
}

void FuzzerEngine::update_ui(bool force)
{
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - window_start_).count();
    if (elapsed >= 1000 || (force && elapsed > 0 && execs_per_sec_ == 0))
    {
        execs_per_sec_ = static_cast<int>(window_execs_ * 1000 / elapsed);
        window_execs_ = 0;
        window_start_ = now;
    }

    if (force || total_execs_ % config_.update_interval == 0)
    {
        ui_->update_stats({execs_per_sec_, get_coverage_count(), get_crash_count(), get_hang_count(),
                           get_corpus_size(), total_execs_});
        ui_->display();
    }
}

void FuzzerEngine::write_target_input(const std::vector<uint8_t> &input)
{
    // Antivirus software may hold the file for a moment
    for (int attempt = 1;; ++attempt)
    {
        std::ofstream file(input_file_, std::ios::binary);
        file.write(reinterpret_cast<const char *>(input.data()), static_cast<std::streamsize>(input.size()));
        file.close();
        if (file)
            return;
        if (attempt == START_ATTEMPTS)
            throw std::runtime_error("Cannot write the target input: " + input_file_);
        Sleep(50);
    }
}

FuzzerEngine::RunStatus FuzzerEngine::execute_target(const std::vector<uint8_t> &input, uint32_t &exit_code)
{
    write_target_input(input);

    std::string command = "\"" + config_.target + "\" \"" + input_file_ + "\"";
    // With a console: keeps Ctrl+C away from the target. Without: the target runs
    // with none, since creating a hidden console each time halves the speed.
    DWORD flags = GetConsoleWindow() ? CREATE_NEW_PROCESS_GROUP : DETACHED_PROCESS;

    STARTUPINFOA si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
    si.wShowWindow = SW_HIDE;
    si.hStdInput = si.hStdOutput = si.hStdError = null_device_;
    PROCESS_INFORMATION pi = {};

    for (int attempt = 1;; ++attempt)
    {
        std::vector<char> buffer(command.begin(), command.end()); // CreateProcess may write to it
        buffer.push_back('\0');
        if (CreateProcessA(config_.target.c_str(), buffer.data(), NULL, NULL, TRUE, flags, NULL, NULL, &si, &pi))
            break;
        DWORD error = GetLastError();
        if (attempt == START_ATTEMPTS)
            throw std::runtime_error("Cannot run " + config_.target + " (Windows error " + std::to_string(error) + ")");
        Sleep(50);
    }

    HANDLE events[] = {pi.hProcess, stop_event_};
    DWORD wait = WaitForMultipleObjects(2, events, FALSE, static_cast<DWORD>(config_.timeout_ms));
    RunStatus status = RunStatus::Finished;
    if (wait != WAIT_OBJECT_0)
    {
        status = wait == WAIT_TIMEOUT ? RunStatus::TimedOut : RunStatus::Stopped;
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 5000); // Releases the input file
    }

    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    exit_code = code;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return status;
}
