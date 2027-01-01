// coverage_collector.cpp
#include "coverage_collector.h"
#include "../instrumentation/instrumentation.h"

// Same ranges as AFL: a loop going from 40 to 41 iterations is not news.
static uint8_t range_bit(uint8_t hits)
{
    if (hits <= 2)
        return hits; // 1, 2
    if (hits == 3)
        return 4;
    if (hits <= 7)
        return 8;
    if (hits <= 15)
        return 16;
    if (hits <= 31)
        return 32;
    if (hits <= 127)
        return 64;
    return 128;
}

CoverageCollector::CoverageCollector() : seen_(FUZZ_MAP_SIZE, 0) {}

Features CoverageCollector::extract(const uint8_t *map, size_t size)
{
    Features features;
    for (size_t i = 0; i < size; ++i)
        if (map[i])
            features.push_back(static_cast<uint32_t>(i << 8) | range_bit(map[i]));
    return features;
}

uint32_t CoverageCollector::signature(const Features &features)
{
    uint32_t hash = 2166136261u; // FNV-1a
    for (uint32_t feature : features)
        hash = (hash ^ (feature >> 8)) * 16777619u;
    return hash;
}

bool CoverageCollector::merge(const Features &features)
{
    bool is_new = false;
    for (uint32_t feature : features)
    {
        uint8_t &seen = seen_[feature >> 8];
        uint8_t bit = static_cast<uint8_t>(feature & 0xFF);
        if (!(seen & bit))
        {
            if (!seen)
                ++edges_;
            seen |= bit;
            is_new = true;
        }
    }
    return is_new;
}
