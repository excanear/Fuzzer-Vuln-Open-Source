// main.cpp
#include "engine/fuzzer_engine.h"
#include <exception>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>
#include <windows.h>

static FuzzerEngine *running_engine = nullptr;

static BOOL WINAPI on_console_event(DWORD event)
{
    if (event != CTRL_C_EVENT && event != CTRL_BREAK_EVENT)
        return FALSE;
    if (running_engine)
        running_engine->stop();
    return TRUE;
}

static void print_usage(const char *program)
{
    std::cerr << "Usage: " << program << " <target> [corpus_dir] [options]\n"
              << "\n"
              << "  corpus_dir        required unless FUZZER_CORPUS_DIR is set\n"
              << "  --timeout <ms>    time limit per execution (default: 5000)\n"
              << "  --max-execs <n>   stop after n executions (0 = no limit)\n"
              << "  --stop-on-crash   stop at the first crash\n"
              << "  --seed <n>        repeat the random sequence of an earlier run\n"
              << "  --config <file>   config file (default: fuzzer_config.ini, if present)\n"
              << "  --gui             show the statistics in a window\n"
              << "  --dry-run         generate inputs without running the target\n"
              << "\n"
              << "Ctrl+C stops and prints a summary." << std::endl;
}

// Priority: command line, then environment, then .ini
static FuzzerConfig read_config(int argc, char *argv[])
{
    const std::vector<std::string> args(argv + 1, argv + argc);
    FuzzerConfig config;

    std::string config_file;
    for (size_t i = 0; i + 1 < args.size(); ++i)
        if (args[i] == "--config")
            config_file = args[i + 1];
    if (!config_file.empty())
        load_config_file(config_file, config);
    else if (std::filesystem::exists("fuzzer_config.ini"))
        load_config_file("fuzzer_config.ini", config);
    load_config_environment(config);

    std::vector<std::string> positional;
    for (size_t i = 0; i < args.size(); ++i)
    {
        const std::string &arg = args[i];
        auto value = [&]() -> const std::string &
        {
            if (i + 1 >= args.size())
                throw std::runtime_error("Missing value for " + arg);
            return args[++i];
        };

        if (arg == "--timeout")
            config.timeout_ms = static_cast<int>(parse_number(arg, value(), 1, 3600000));
        else if (arg == "--max-execs")
            config.max_execs = parse_number(arg, value(), 0, INT64_MAX);
        else if (arg == "--seed")
            config.seed = static_cast<uint32_t>(parse_number(arg, value(), 1, UINT32_MAX));
        else if (arg == "--config")
            value(); // Already read
        else if (arg == "--stop-on-crash")
            config.stop_on_crash = true;
        else if (arg == "--gui")
            config.use_gui = true;
        else if (arg == "--dry-run")
            config.dry_run = true;
        else if (arg.rfind("--", 0) == 0)
            throw std::runtime_error("Unknown option: " + arg);
        else
            positional.push_back(arg);
    }

    if (positional.size() > 2)
        throw std::runtime_error("Unexpected argument: " + positional[2]);
    if (positional.size() == 2)
        config.corpus_dir = positional[1];
    config.target = positional.empty() ? "" : positional[0];
    return config;
}

int main(int argc, char *argv[])
{
    if (argc < 2 || std::string(argv[1]) == "--help")
    {
        print_usage(argv[0]);
        return argc < 2 ? 1 : 0;
    }

    try
    {
        FuzzerEngine engine(read_config(argc, argv));
        std::cerr << "Random seed: " << engine.get_seed() << " (repeat with --seed)" << std::endl;

        running_engine = &engine;
        SetConsoleCtrlHandler(on_console_event, TRUE);
        engine.run();
        SetConsoleCtrlHandler(on_console_event, FALSE);
        running_engine = nullptr;

        std::cerr << "\nFinished: " << engine.get_total_execs() << " executions, "
                  << engine.get_crash_count() << " crashes, " << engine.get_hang_count() << " hangs." << std::endl;
        return 0;
    }
    catch (const std::exception &e)
    {
        std::cerr << "\nError: " << e.what() << std::endl;
        return 1;
    }
}
