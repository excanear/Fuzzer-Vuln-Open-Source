// dictionary_mutator.c
#include "mutator_api.h"
#include <string.h>

#define MAX_TOKENS 1024
#define MAX_TOKEN_SIZE 128

typedef struct {
    uint8_t data[MAX_TOKEN_SIZE];
    size_t size;
} token_t;

static token_t tokens[MAX_TOKENS];
static uint32_t num_tokens = 0;

void dictionary_clear(void)
{
    num_tokens = 0;
}

int dictionary_add(const uint8_t *token, size_t size)
{
    if (num_tokens >= MAX_TOKENS || size == 0 || size > MAX_TOKEN_SIZE)
        return 0;
    memcpy(tokens[num_tokens].data, token, size);
    tokens[num_tokens].size = size;
    num_tokens++;
    return 1;
}

// Inserts a token, or writes it over the existing bytes.
static void dictionary_mutate(input_t *input, void *context)
{
    const token_t *token;
    (void)context;

    if (num_tokens == 0)
        return;
    token = &tokens[fuzz_rand(num_tokens)];

    if (token->size <= input->size && fuzz_rand(2))
        memcpy(input->data + fuzz_rand((uint32_t)(input->size - token->size + 1)), token->data, token->size);
    else
        input_insert(input, fuzz_rand((uint32_t)input->size + 1), token->data, token->size);
}

void init_dictionary_mutator(void)
{
    static const char *builtin[] = {"admin", "password", "root", "<script>"};
    size_t i;

    if (num_tokens == 0)
        for (i = 0; i < sizeof(builtin) / sizeof(builtin[0]); i++)
            dictionary_add((const uint8_t *)builtin[i], strlen(builtin[i]));
    register_mutator("dictionary", dictionary_mutate, NULL);
}
