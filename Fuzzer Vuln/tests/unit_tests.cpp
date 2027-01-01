// unit_tests.cpp
#include "../src/engine/config.h"
#include "../src/engine/coverage_collector.h"
#include "../src/engine/crash_detector.h"
#include "../src/engine/input_scheduler.h"
#include "../src/engine/mutator_api.h"
#include "../src/instrumentation/instrumentation.h"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <windows.h>

namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

static int failures = 0;

#define CHECK(condition)                                                            \
    do                                                                              \
    {                                                                               \
        if (!(condition))                                                           \
        {                                                                           \
            ++failures;                                                             \
            std::cout << "FAILED line " << __LINE__ << ": " #condition << std::endl; \
        }                                                                           \
    } while (0)

static Bytes bytes(const std::string &text) { return Bytes(text.begin(), text.end()); }

static void write_text(const fs::path &path, const std::string &text)
{
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

static std::string config_error(const fs::path &path, const std::string &text)
{
    write_text(path, text);
    FuzzerConfig config;
    try
    {
        load_config_file(path.string(), config);
    }
    catch (const std::exception &e)
    {
        return e.what();
    }
    return "";
}

static void test_config(const fs::path &dir)
{
    fs::path ini = dir / "test.ini";
    write_text(ini, "; comment\r\n[General]\r\nTimeoutMs = 123\r\nMaxExecs=7\r\n[Mutators]\n"
                    "EnableDictionary = false\nDictionaryFile = d.txt\n[UI]\nUpdateInterval = 3\n");
    FuzzerConfig config;
    load_config_file(ini.string(), config);
    CHECK(config.timeout_ms == 123);
    CHECK(config.max_execs == 7);
    CHECK(!config.enable_dictionary);
    CHECK(fs::path(config.dictionary_file) == dir / "d.txt");
    CHECK(config.update_interval == 3);

    CHECK(!config_error(ini, "[General]\nTimeoutMs = abc\n").empty());
    CHECK(!config_error(ini, "[General]\nTimeoutMs = 0\n").empty());
    CHECK(!config_error(ini, "[General]\nTypo = 1\n").empty());
}

static void test_coverage()
{
    Bytes map(FUZZ_MAP_SIZE, 0);
    CoverageCollector coverage;
    map[10] = 1;
    map[FUZZ_MAP_SIZE - 1] = 1;
    Features first = CoverageCollector::extract(map.data(), map.size());
    CHECK(first.size() == 2);
    CHECK(coverage.merge(first));
    CHECK(!coverage.merge(first));
    CHECK(coverage.get_coverage_count() == 2);

    map[10] = 2; // Same edge, more hits: new feature, same path and edge count
    Features second = CoverageCollector::extract(map.data(), map.size());
    CHECK(coverage.merge(second));
    CHECK(coverage.get_coverage_count() == 2);
    CHECK(CoverageCollector::signature(first) == CoverageCollector::signature(second));

    map[11] = 1;
    CHECK(CoverageCollector::signature(CoverageCollector::extract(map.data(), map.size())) !=
          CoverageCollector::signature(first));
}

static void test_crashes(const fs::path &dir)
{
    using Result = CrashDetector::Result;
    CHECK(CrashDetector::classify(0) == Result::Ok);
    CHECK(CrashDetector::classify(1) == Result::Ok);
    CHECK(CrashDetector::classify(0xFFFFFFFF) == Result::Ok); // return -1
    CHECK(CrashDetector::classify(0xC000013A) == Result::Ok);
    CHECK(CrashDetector::classify(0xC0000005) == Result::Crash);
    CHECK(CrashDetector::classify(0xC0000094) == Result::Crash);
    CHECK(CrashDetector::classify(0xC00000FD) == Result::Crash);
    CHECK(CrashDetector::classify(0xC0000409) == Result::Crash);
    CHECK(CrashDetector::classify(0xC0000135) == Result::CannotStart);

    fs::path corpus = dir / "crash_corpus"; // Does not exist yet
    CrashDetector detector(corpus.string());
    CHECK(detector.save_crash(bytes("x"), 0xC0000005, 1));
    CHECK(!detector.save_crash(bytes("y"), 0xC0000005, 1));
    CHECK(detector.save_crash(bytes("z"), 0xC0000005, 2)); // Same type, another path
    CHECK(detector.get_crash_count() == 2);
    CHECK(fs::file_size(corpus / "crashes/crash_access_violation_c0000005_00000001") == 1);
    CHECK(detector.save_hang(bytes("h"), 3));
    CHECK(fs::exists(corpus / "hangs/hang_00000003"));
}

static void test_scheduler(const fs::path &dir)
{
    fs::path corpus = dir / "corpus";
    write_text(corpus / "seeds/b.txt", "BBBB");
    write_text(corpus / "seeds/a.txt", "AA");
    write_text(corpus / "seeds/copy.txt", "AA");
    write_text(corpus / "queue/id_000007", "QQ");

    InputScheduler scheduler(corpus.string());
    Bytes input;
    CHECK(scheduler.next_pending(input) && input == bytes("AA"));
    CHECK(scheduler.next_pending(input) && input == bytes("BBBB"));
    CHECK(scheduler.next_pending(input) && input == bytes("QQ"));
    CHECK(!scheduler.next_pending(input));

    scheduler.add_input(bytes("long input"), {1, 2}, false);
    scheduler.add_input(bytes("new"), {1, 2, 3}, true);
    CHECK(fs::exists(corpus / "queue/id_000008")); // Does not overwrite the old queue
    scheduler.add_input(bytes("uninstrumented"), {}, false);
    CHECK(scheduler.minimize() == 1);
    CHECK(scheduler.get_corpus_size() == 2);
    CHECK(scheduler.get_corpus()[0].data == bytes("new"));

    for (int i = 0; i < 100; ++i) // Inputs are reused, never used up
        CHECK(!scheduler.select().empty());
}

static void test_walk(const fs::path &dir)
{
    InputScheduler scheduler((dir / "walk").string());
    for (const Bytes &data : {bytes("Hi"), Bytes{0x00, 0xFF}})
    {
        scheduler.add_input(data, {}, false);
        std::set<Bytes> seen;
        Bytes input;
        for (int i = 0; i < 2 * 255; ++i)
        {
            CHECK(scheduler.next_walk(input) && input.size() == 2 && input != data);
            seen.insert(input);
        }
        CHECK(seen.size() == 2 * 255); // Every value in every byte, no repeats
        CHECK(!scheduler.next_walk(input));
    }
}

static std::vector<Bytes> mutate_many(uint32_t seed, int count)
{
    std::vector<CorpusEntry> corpus = {{bytes("first entry"), {}, 0}, {bytes("SECOND"), {}, 0}};
    MutatorAPI mutators(seed, true, "");
    mutators.set_corpus(corpus);
    std::vector<Bytes> results;
    for (int i = 0; i < count; ++i)
    {
        Bytes input = bytes("Hello World");
        mutators.apply_mutations(input);
        results.push_back(input);
    }
    return results;
}

static void test_mutators(const fs::path &dir)
{
    std::vector<Bytes> run = mutate_many(1, 5000);
    CHECK(run == mutate_many(1, 5000));
    CHECK(run != mutate_many(2, 5000));
    CHECK(std::set<Bytes>(run.begin(), run.end()).size() > 2500);

    bool spliced = false, dictionary = false;
    for (const Bytes &input : run)
    {
        std::string text(input.begin(), input.end());
        spliced |= text.find("COND") != std::string::npos;
        dictionary |= text.find("<script>") != std::string::npos;
    }
    CHECK(spliced);
    CHECK(dictionary);

    write_text(dir / "dict.txt", "# comment\r\nMAGIC_TOKEN\r\n");
    MutatorAPI custom(1, true, (dir / "dict.txt").string());
    bool found = false;
    for (int i = 0; i < 5000; ++i)
    {
        Bytes input;
        custom.apply_mutations(input); // Empty input must not fail
        std::string text(input.begin(), input.end());
        found |= text.find("MAGIC_TOKEN") != std::string::npos;
        CHECK(text.find("<script>") == std::string::npos);
    }
    CHECK(found);

    Bytes large(MAX_INPUT_SIZE, 'x');
    for (int i = 0; i < 2000; ++i)
        custom.apply_mutations(large);
    CHECK(large.size() <= MAX_INPUT_SIZE);
}

static void test_instrumentation()
{
    instrument_basic_block(1); // Outside the fuzzer: no map, no effect
    CHECK(create_coverage_map());
    reset_coverage_map();
    __afl_prev_loc = 0;
    instrument_basic_block(0xFFFFFFFF); // Must stay inside the map
    CHECK(__afl_area_ptr[FUZZ_MAP_SIZE - 1] == 1);
    reset_coverage_map();
    CHECK(__afl_area_ptr[FUZZ_MAP_SIZE - 1] == 0);
}

int main()
{
    fs::path dir = fs::temp_directory_path() / ("fuzzervuln_tests_" + std::to_string(GetCurrentProcessId()));
    try
    {
        test_config(dir);
        test_coverage();
        test_crashes(dir);
        test_scheduler(dir);
        test_walk(dir);
        test_mutators(dir);
        test_instrumentation();
    }
    catch (const std::exception &e)
    {
        ++failures;
        std::cout << "FAILED with exception: " << e.what() << std::endl;
    }
    std::error_code ignored;
    fs::remove_all(dir, ignored);
    std::cout << (failures ? "Unit tests FAILED" : "Unit tests passed") << std::endl;
    return failures ? 1 : 0;
}
