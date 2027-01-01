// mutator_api.h
#ifndef MUTATOR_API_H
#define MUTATOR_API_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Inputs never grow past this size through mutation.
#define MAX_INPUT_SIZE (64 * 1024)

// Input being mutated. `data` always comes from malloc: a mutator that needs a
// different size must use realloc and update `data` and `size`.
typedef struct {
    uint8_t *data;
    size_t size;
} input_t;

// Mutator function type
typedef void (*mutator_func)(input_t *input, void *context);

// Mutator registry
typedef struct {
    const char *name;
    mutator_func func;
    void *context;
} mutator_t;

// Current corpus, kept up to date by the engine and used for splicing.
extern input_t *global_corpus;
extern int global_corpus_size;

void register_mutator(const char *name, mutator_func func, void *context);
void mutate_input(input_t *input);
void init_mutators(int enable_dictionary);

// Random numbers. rand() only reaches 32767 on Windows.
void fuzz_srand(uint32_t seed);
uint32_t fuzz_rand(uint32_t limit); // 0 .. limit-1 (0 when limit is 0)

// Dictionary: replaces the built-in tokens.
void dictionary_clear(void);
int dictionary_add(const uint8_t *token, size_t size);

// Appends bytes at `pos`, shifting the rest. Returns 0 if it does not fit.
int input_insert(input_t *input, size_t pos, const uint8_t *bytes, size_t size);

#ifdef __cplusplus
}
#endif

#endif
