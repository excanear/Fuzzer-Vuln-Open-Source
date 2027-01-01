// coverage_collector.h
#ifndef COVERAGE_COLLECTOR_H
#define COVERAGE_COLLECTOR_H

#include <cstddef>
#include <cstdint>
#include <vector>

// A feature is an edge plus a range of hit counts: (edge << 8) | range bit.
using Features = std::vector<uint32_t>;

class CoverageCollector
{
public:
    CoverageCollector();

    // Reads the features hit by one execution from the map.
    static Features extract(const uint8_t *map, size_t size);

    // Identifies the path by its edges, ignoring how often each was hit.
    static uint32_t signature(const Features &features);

    // Records the features; returns true if any had not been seen before.
    bool merge(const Features &features);

    // Number of distinct edges seen.
    int get_coverage_count() const { return edges_; }

private:
    std::vector<uint8_t> seen_;
    int edges_ = 0;
};

#endif
