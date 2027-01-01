// arithmetic_mutator.c
#include "mutator_api.h"
#include <string.h>

// Adds or subtracts 1..35 from an 8, 16 or 32-bit little-endian integer.
static void arithmetic_mutate(input_t *input, void *context)
{
    size_t width = (size_t)1 << fuzz_rand(3);
    uint32_t value = 0, delta;
    size_t pos;
    (void)context;

    if (input->size == 0)
        return;
    while (width > input->size)
        width /= 2;

    pos = fuzz_rand((uint32_t)(input->size - width + 1));
    delta = fuzz_rand(35) + 1;
    memcpy(&value, input->data + pos, width);
    value = fuzz_rand(2) ? value + delta : value - delta;
    memcpy(input->data + pos, &value, width);
}

void init_arithmetic_mutator(void)
{
    register_mutator("arithmetic", arithmetic_mutate, NULL);
}
