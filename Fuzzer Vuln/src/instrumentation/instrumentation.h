// instrumentation.h
#ifndef INSTRUMENTATION_H
#define INSTRUMENTATION_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Coverage map size: 64KB, one byte per edge.
#define FUZZ_MAP_SIZE (1 << 16)

// Environment variable through which the fuzzer tells the target the name of
// the shared memory. Each fuzzer process uses its own, so several can run at once.
#define FUZZ_SHM_ENV "FUZZERVULN_SHM"

// Coverage map in shared memory (NULL when not running under the fuzzer).
extern uint8_t *__afl_area_ptr;

// Previous location, for edge coverage.
extern uint32_t __afl_prev_loc;

// Target side: attaches to the fuzzer's map. Does nothing outside the fuzzer.
void init_instrumentation(void);

// Target side: marks a basic block as executed.
void instrument_basic_block(uint32_t cur_loc);

// Fuzzer side: creates the map and publishes its name. Returns 1 on success.
int create_coverage_map(void);

// Fuzzer side: clears the map before each execution.
void reset_coverage_map(void);

#ifdef __cplusplus
}
#endif

#endif
