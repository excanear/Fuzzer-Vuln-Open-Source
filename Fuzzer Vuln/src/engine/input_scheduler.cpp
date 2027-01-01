// input_scheduler.cpp
#include "input_scheduler.h"
#include "../mutators/mutator_api.h"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <stdexcept>

namespace fs = std::filesystem;

void write_input_file(const std::string &path, const std::vector<uint8_t> &data)
{
    fs::create_directories(fs::path(path).parent_path());
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char *>(data.data()), static_cast<std::streamsize>(data.size()));
    file.close();
    if (!file)
        throw std::runtime_error("Cannot write file: " + path);
}

InputScheduler::InputScheduler(const std::string &corpus_dir) : queue_dir_(corpus_dir + "/queue")
{
    load_directory(corpus_dir + "/seeds");
    load_directory(queue_dir_);

    if (pending_.empty())
    {
        std::cerr << "No inputs in " << corpus_dir << "/seeds; starting from \"Hello World\"" << std::endl;
        const std::string seed = "Hello World";
        pending_.emplace_back(seed.begin(), seed.end());
    }
}

void InputScheduler::load_directory(const std::string &dir)
{
    if (!fs::is_directory(dir))
        return;

    std::vector<fs::path> files;
    for (const auto &item : fs::directory_iterator(dir))
        if (item.is_regular_file())
            files.push_back(item.path());
    std::sort(files.begin(), files.end()); // Same order on every run

    for (const auto &path : files)
    {
        unsigned id;
        if (std::sscanf(path.filename().string().c_str(), "id_%u", &id) == 1)
            next_id_ = std::max(next_id_, id + 1);

        if (fs::file_size(path) > MAX_INPUT_SIZE)
        {
            std::cerr << "Skipping " << path.string() << ": larger than 64 KB" << std::endl;
            continue;
        }
        std::ifstream file(path, std::ios::binary);
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        if (known_.insert(data).second)
            pending_.push_back(std::move(data));
    }
}

bool InputScheduler::next_pending(std::vector<uint8_t> &input)
{
    if (pending_.empty())
        return false;
    input = std::move(pending_.front());
    pending_.pop_front();
    return true;
}

void InputScheduler::add_input(const std::vector<uint8_t> &input, const Features &features, bool save)
{
    bool is_new = known_.insert(input).second;
    corpus_.push_back({input, features, 0});
    if (save && is_new)
    {
        char name[32];
        std::snprintf(name, sizeof(name), "/id_%06u", next_id_++);
        write_input_file(queue_dir_ + name, input);
    }
}

const std::vector<uint8_t> &InputScheduler::select() const
{
    uint32_t size = static_cast<uint32_t>(corpus_.size());
    uint32_t recent = std::min<uint32_t>(size, 4);
    uint32_t index = fuzz_rand(2) ? size - 1 - fuzz_rand(recent) : fuzz_rand(size);
    return corpus_.at(index).data;
}

// Byte to write at a given step. In text inputs, printable values come first.
static void walk_position(const std::vector<uint8_t> &data, uint32_t step, size_t &pos, uint8_t &value)
{
    const uint32_t first = 0x20, printable = 95, others = 256 - printable;
    bool is_text = std::all_of(data.begin(), data.end(),
                               [](uint8_t c) { return (c >= 0x20 && c < 0x7F) || c == '\n' || c == '\r' || c == '\t'; });
    uint32_t text_steps = static_cast<uint32_t>(data.size()) * printable;

    if (!is_text)
    {
        pos = step / 256;
        value = static_cast<uint8_t>(step % 256);
    }
    else if (step < text_steps)
    {
        pos = step / printable;
        value = static_cast<uint8_t>(first + step % printable);
    }
    else
    {
        uint32_t rest = (step - text_steps) % others;
        pos = (step - text_steps) / others;
        value = static_cast<uint8_t>(rest < first ? rest : rest + printable);
    }
}

bool InputScheduler::next_walk(std::vector<uint8_t> &input)
{
    const size_t max_size = 256; // Larger inputs would take too long

    for (auto entry = corpus_.rbegin(); entry != corpus_.rend(); ++entry)
    {
        if (entry->data.size() > max_size)
            continue;
        while (entry->walk_step < entry->data.size() * 256)
        {
            size_t pos;
            uint8_t value;
            walk_position(entry->data, entry->walk_step++, pos, value);
            if (entry->data[pos] == value)
                continue;
            input = entry->data;
            input[pos] = value;
            return true;
        }
    }
    return false;
}

int InputScheduler::minimize()
{
    std::map<uint32_t, size_t> best; // feature -> smallest input that hits it
    for (size_t i = 0; i < corpus_.size(); ++i)
        for (uint32_t feature : corpus_[i].features)
        {
            auto it = best.emplace(feature, i).first;
            if (corpus_[i].data.size() < corpus_[it->second].data.size())
                it->second = i;
        }

    std::set<size_t> keep;
    for (const auto &item : best)
        keep.insert(item.second);

    std::vector<CorpusEntry> kept;
    for (size_t i = 0; i < corpus_.size(); ++i)
        if (corpus_[i].features.empty() || keep.count(i))
            kept.push_back(std::move(corpus_[i]));

    int removed = static_cast<int>(corpus_.size() - kept.size());
    corpus_ = std::move(kept);
    return removed;
}
