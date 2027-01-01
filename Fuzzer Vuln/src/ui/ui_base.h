// ui_base.h
#ifndef UI_BASE_H
#define UI_BASE_H

struct FuzzStats
{
    int execs_per_sec = 0;
    int coverage = 0;
    int crashes = 0;
    int hangs = 0;
    int corpus_size = 0;
    long long total_execs = 0;
};

class UI
{
public:
    virtual ~UI() = default;
    virtual void update_stats(const FuzzStats &stats) = 0;
    virtual void display() = 0;
};

#endif
