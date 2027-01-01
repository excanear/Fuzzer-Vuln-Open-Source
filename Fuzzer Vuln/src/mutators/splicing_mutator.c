// splicing_mutator.c
#include "mutator_api.h"
#include <stdlib.h>
#include <string.h>

// Joins the start of the input with the end of another corpus entry.
static void splicing_mutate(input_t *input, void *context)
{
    const input_t *other;
    size_t head, tail;
    uint8_t *joined;
    (void)context;

    if (global_corpus_size < 2)
        return;
    other = &global_corpus[fuzz_rand((uint32_t)global_corpus_size)];
    head = fuzz_rand((uint32_t)input->size + 1);
    tail = fuzz_rand((uint32_t)other->size + 1);
    if (head + tail == 0 || head + tail > MAX_INPUT_SIZE)
        return;

    joined = (uint8_t *)realloc(input->data, head + tail);
    if (!joined)
        return;
    memcpy(joined + head, other->data + other->size - tail, tail);
    input->data = joined;
    input->size = head + tail;
}

void init_splicing_mutator(void)
{
    register_mutator("splicing", splicing_mutate, NULL);
}
