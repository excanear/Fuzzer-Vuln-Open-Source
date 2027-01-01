// config.h
#ifndef CONFIG_H
#define CONFIG_H

#include <cstdint>
#include <string>

struct FuzzerConfig
{
    std::string target;
    std::string corpus_dir;
    int timeout_ms = 5000;
    long long max_execs = 0; // 0 = no limit
    int update_interval = 10; // Executions between screen updates
    bool enable_dictionary = true;
    std::string dictionary_file; // Empty = built-in tokens
    bool dry_run = false;
    bool use_gui = false;
    bool stop_on_crash = false;
    uint32_t seed = 0; // 0 = random
};

// Reads the .ini. Throws if the file has an unknown key or an invalid value.
void load_config_file(const std::string &path, FuzzerConfig &config);

// Reads FUZZER_CORPUS_DIR and FUZZER_TIMEOUT.
void load_config_environment(FuzzerConfig &config);

// Converts a whole number within a range. Throws with `name` in the message.
long long parse_number(const std::string &name, const std::string &text, long long min, long long max);

#endif
