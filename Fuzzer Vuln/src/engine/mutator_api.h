// mutator_api.h (C++ wrapper)
#ifndef MUTATOR_API_HPP
#define MUTATOR_API_HPP

#include <string>
#include <vector>

#include "../mutators/mutator_api.h"
#include "input_scheduler.h"

class MutatorAPI
{
public:
    // dictionary_file empty: uses the built-in tokens.
    MutatorAPI(uint32_t seed, bool enable_dictionary, const std::string &dictionary_file);
    ~MutatorAPI();

    void apply_mutations(std::vector<uint8_t> &input);

    // Must be called whenever the corpus changes: splicing reads from it.
    void set_corpus(std::vector<CorpusEntry> &corpus);

private:
    std::vector<input_t> views_;
};

#endif
