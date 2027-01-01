// mutator_api.c
#include "mutator_api.h"
#include <stdlib.h>
#include <string.h>

extern void init_bitflip_mutator(void);
extern void init_byteflip_mutator(void);
extern void init_arithmetic_mutator(void);
extern void init_random_byte_mutator(void);
extern void init_dictionary_mutator(void);
extern void init_splicing_mutator(void);

#define MAX_MUTATORS 32
static mutator_t mutators[MAX_MUTATORS];
static int num_mutators = 0;

input_t *global_corpus = NULL;
int global_corpus_size = 0;

static uint32_t rng_state = 0x9E3779B9u;

void fuzz_srand(uint32_t seed)
{
    rng_state = seed ? seed : 0x9E3779B9u; // xorshift never leaves zero
}

uint32_t fuzz_rand(uint32_t limit)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return limit ? rng_state % limit : 0;
}

int input_insert(input_t *input, size_t pos, const uint8_t *bytes, size_t size)
{
    uint8_t *grown;

    if (size == 0 || input->size + size > MAX_INPUT_SIZE)
        return 0;
    grown = (uint8_t *)realloc(input->data, input->size + size);
    if (!grown)
        return 0;
    memmove(grown + pos + size, grown + pos, input->size - pos);
    memcpy(grown + pos, bytes, size);
    input->data = grown;
    input->size += size;
    return 1;
}

void register_mutator(const char *name, mutator_func func, void *context)
{
    if (num_mutators >= MAX_MUTATORS)
        return;
    mutators[num_mutators].name = name;
    mutators[num_mutators].func = func;
    mutators[num_mutators].context = context;
    num_mutators++;
}

void mutate_input(input_t *input)
{
    int idx;

    if (num_mutators == 0)
        return;
    idx = (int)fuzz_rand((uint32_t)num_mutators);
    mutators[idx].func(input, mutators[idx].context);
}

void init_mutators(int enable_dictionary)
{
    num_mutators = 0; // The GUI starts more than one session per process
    init_bitflip_mutator();
    init_byteflip_mutator();
    init_arithmetic_mutator();
    init_random_byte_mutator();
    init_splicing_mutator();
    if (enable_dictionary)
        init_dictionary_mutator();
}
