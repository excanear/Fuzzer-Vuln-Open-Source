// bitflip_mutator.c
#include "mutator_api.h"

static void bitflip_mutate(input_t *input, void *context)
{
    (void)context;
    if (input->size == 0)
        return;
    input->data[fuzz_rand((uint32_t)input->size)] ^= (uint8_t)(1u << fuzz_rand(8));
}

void init_bitflip_mutator(void)
{
    register_mutator("bitflip", bitflip_mutate, NULL);
}
