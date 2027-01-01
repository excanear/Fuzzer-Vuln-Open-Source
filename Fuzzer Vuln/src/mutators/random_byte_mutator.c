// random_byte_mutator.c
#include "mutator_api.h"

// Replaces or inserts a random byte.
static void random_byte_mutate(input_t *input, void *context)
{
    uint8_t value = (uint8_t)fuzz_rand(256);
    (void)context;

    if (input->size == 0 || fuzz_rand(4) == 0)
        input_insert(input, fuzz_rand((uint32_t)input->size + 1), &value, 1);
    else
        input->data[fuzz_rand((uint32_t)input->size)] = value;
}

void init_random_byte_mutator(void)
{
    register_mutator("random_byte", random_byte_mutate, NULL);
}
