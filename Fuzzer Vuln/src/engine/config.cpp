// config.cpp
#include "config.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <stdexcept>

static std::string trim(const std::string &text)
{
    size_t begin = text.find_first_not_of(" \t\r");
    if (begin == std::string::npos)
        return "";
    return text.substr(begin, text.find_last_not_of(" \t\r") - begin + 1);
}

long long parse_number(const std::string &name, const std::string &text, long long min, long long max)
{
    size_t used = 0;
    long long value = 0;
    try
    {
        value = std::stoll(text, &used);
    }
    catch (const std::exception &)
    {
        used = 0;
    }
    if (used == 0 || used != text.size() || value < min || value > max)
        throw std::runtime_error("Invalid value for " + name + ": \"" + text + "\" (expected " +
                                 std::to_string(min) + " to " + std::to_string(max) + ")");
    return value;
}

static bool parse_bool(const std::string &name, const std::string &text)
{
    if (text == "true" || text == "1")
        return true;
    if (text == "false" || text == "0")
        return false;
    throw std::runtime_error("Invalid value for " + name + ": \"" + text + "\" (expected true or false)");
}

void load_config_file(const std::string &path, FuzzerConfig &config)
{
    std::ifstream file(path);
    if (!file)
        throw std::runtime_error("Cannot open config file: " + path);

    std::string line, section;
    while (std::getline(file, line))
    {
        line = trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#')
            continue;
        if (line.front() == '[' && line.back() == ']')
        {
            section = line.substr(1, line.size() - 2);
            continue;
        }

        size_t equals = line.find('=');
        if (equals == std::string::npos)
            throw std::runtime_error("Invalid line in " + path + ": " + line);
        std::string key = section + "." + trim(line.substr(0, equals));
        std::string value = trim(line.substr(equals + 1));

        if (key == "General.TimeoutMs")
            config.timeout_ms = static_cast<int>(parse_number(key, value, 1, 3600000));
        else if (key == "General.MaxExecs")
            config.max_execs = parse_number(key, value, 0, INT64_MAX);
        else if (key == "Mutators.EnableDictionary")
            config.enable_dictionary = parse_bool(key, value);
        else if (key == "Mutators.DictionaryFile")
            // Relative to the .ini, not to the current directory
            config.dictionary_file = value.empty() ? "" : (std::filesystem::path(path).parent_path() / value).string();
        else if (key == "UI.UpdateInterval")
            config.update_interval = static_cast<int>(parse_number(key, value, 1, 1000000));
        else
            throw std::runtime_error("Unknown key in " + path + ": " + key);
    }
}

void load_config_environment(FuzzerConfig &config)
{
    if (const char *dir = std::getenv("FUZZER_CORPUS_DIR"))
        config.corpus_dir = dir;
    if (const char *timeout = std::getenv("FUZZER_TIMEOUT"))
        config.timeout_ms = static_cast<int>(parse_number("FUZZER_TIMEOUT", timeout, 1, 3600000));
}
