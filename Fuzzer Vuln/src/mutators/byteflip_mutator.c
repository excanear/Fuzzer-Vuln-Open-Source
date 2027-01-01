// byteflip_mutator.c
#include "mutator_api.h"

static void byteflip_mutate(input_t *input, void *context)
{
    (void)context;
    if (input->size == 0)
        return;
    input->data[fuzz_rand((uint32_t)input->size)] ^= 0xFF;
}

void init_byteflip_mutator(void)
{
    register_mutator("byteflip", byteflip_mutate, NULL);
}
