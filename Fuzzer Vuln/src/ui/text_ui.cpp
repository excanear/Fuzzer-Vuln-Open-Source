// text_ui.cpp
#include "text_ui.h"
#include <cstdio>
#include <io.h>

TextUI::TextUI() : is_console_(_isatty(_fileno(stderr)) != 0) {}

void TextUI::display()
{
    // On a console, rewrites the same line; in a log file, one line per update
    std::fprintf(stderr, "%sExecs/sec: %d | Total: %lld | Coverage: %d | Crashes: %d | Hangs: %d | Corpus: %d   %s",
                 is_console_ ? "\r" : "", stats_.execs_per_sec, stats_.total_execs, stats_.coverage,
                 stats_.crashes, stats_.hangs, stats_.corpus_size, is_console_ ? "" : "\n");
    std::fflush(stderr);
}
