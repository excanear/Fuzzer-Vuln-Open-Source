// input_scheduler.h
#ifndef INPUT_SCHEDULER_H
#define INPUT_SCHEDULER_H

#include "coverage_collector.h"
#include <cstdint>
#include <deque>
#include <set>
#include <string>
#include <vector>

struct CorpusEntry
{
    std::vector<uint8_t> data;
    Features features; // What this input covers (empty if not instrumented)
    uint32_t walk_step = 0; // Progress of next_walk()
};

// Writes a file, creating its directory. Throws if it cannot.
void write_input_file(const std::string &path, const std::vector<uint8_t> &data);

class InputScheduler
{
public:
    // Loads seeds/ and, to resume an earlier session, queue/.
    explicit InputScheduler(const std::string &corpus_dir);

    // Loaded inputs, which must run once unmodified before fuzzing starts.
    bool next_pending(std::vector<uint8_t> &input);

    // Adds to the corpus. save: also writes it to queue/.
    void add_input(const std::vector<uint8_t> &input, const Features &features, bool save);

    // Picks an input to mutate; half of the time, a recent one.
    const std::vector<uint8_t> &select() const;

    // Systematic search: tries every value in every byte of each entry, newest
    // entry first. Returns false when there is nothing left to try.
    bool next_walk(std::vector<uint8_t> &input);

    // Keeps only the smallest input for each feature. Returns how many were removed.
    int minimize();

    int get_corpus_size() const { return static_cast<int>(corpus_.size()); }
    std::vector<CorpusEntry> &get_corpus() { return corpus_; }

private:
    std::string queue_dir_;
    std::deque<std::vector<uint8_t>> pending_;
    std::vector<CorpusEntry> corpus_;
    std::set<std::vector<uint8_t>> known_;
    unsigned next_id_ = 0;

    void load_directory(const std::string &dir);
};

#endif
