// mutator_api.cpp
#include "mutator_api.h"
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <stdexcept>

MutatorAPI::MutatorAPI(uint32_t seed, bool enable_dictionary, const std::string &dictionary_file)
{
    fuzz_srand(seed);
    dictionary_clear();
    if (enable_dictionary && !dictionary_file.empty())
    {
        std::ifstream file(dictionary_file);
        if (!file)
            throw std::runtime_error("Cannot open dictionary file: " + dictionary_file);
        std::string line;
        while (std::getline(file, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (!line.empty() && line[0] != '#')
                dictionary_add(reinterpret_cast<const uint8_t *>(line.data()), line.size());
        }
    }
    init_mutators(enable_dictionary ? 1 : 0);
}

MutatorAPI::~MutatorAPI()
{
    global_corpus = nullptr;
    global_corpus_size = 0;
}

void MutatorAPI::set_corpus(std::vector<CorpusEntry> &corpus)
{
    views_.clear();
    for (auto &entry : corpus)
        views_.push_back({entry.data.data(), entry.data.size()});
    global_corpus = views_.data();
    global_corpus_size = static_cast<int>(views_.size());
}

void MutatorAPI::apply_mutations(std::vector<uint8_t> &input)
{
    // The C mutators may realloc in.data, so it must come from malloc.
    input_t in;
    in.size = input.size();
    in.data = static_cast<uint8_t *>(std::malloc(in.size ? in.size : 1));
    if (!in.data)
        return;
    if (in.size)
        std::memcpy(in.data, input.data(), in.size);

    // 1, 2 or 4 stacked mutations
    for (int i = 1 << fuzz_rand(3); i > 0; --i)
        mutate_input(&in);

    input.assign(in.data, in.data + in.size);
    std::free(in.data);
}
