# Arquitetura

## Fluxo

1. Cada entrada de `seeds/` e `queue/` roda uma vez, sem alteração, para medir a cobertura inicial.
2. O laço alterna duas fontes de entradas:
   - **busca sistemática** (`InputScheduler::next_walk`): todos os valores em cada byte das entradas de até 256 bytes, começando pela mais recente;
   - **mutação aleatória**: uma entrada do corpus com 1, 2 ou 4 mutações. Metade das vezes, uma das 4 mais recentes.
3. O alvo roda em um processo novo, com o caminho da entrada como argumento.
4. Se houve cobertura nova e o alvo terminou bem, a entrada vai para o corpus e para `queue/`.
5. Crashes e estouros de tempo são salvos uma vez por caminho de execução.
6. A cada 1000 execuções, o corpus em memória fica só com a menor entrada para cada trecho de cobertura.

## Módulos

| Módulo | Papel |
|---|---|
| `engine/fuzzer_engine` | Laço principal e execução do alvo |
| `engine/input_scheduler` | Corpus, escolha de entradas e minimização |
| `engine/coverage_collector` | Interpreta o mapa de cobertura |
| `engine/crash_detector` | Classifica e salva crashes e travamentos |
| `engine/config` | `.ini` e variáveis de ambiente |
| `engine/mutator_api` | Ponte entre o C++ e os mutadores em C |
| `mutators/` | Mutadores e gerador de números aleatórios |
| `instrumentation/` | Mapa de cobertura, usado pelo fuzzer e pelo alvo |
| `ui/` | Estatísticas no console e em janela |

## Cobertura

O mapa tem 64 KB de memória compartilhada, um byte por aresta. O índice é `(bloco_anterior >> 1) ^ bloco_atual` e o byte conta as passagens, até 255. O fuzzer zera o mapa antes de cada execução.

Cada sessão cria um mapa com nome próprio e o informa ao alvo pela variável `FUZZERVULN_SHM`. Assim, vários fuzzers podem rodar ao mesmo tempo. Fora do fuzzer, a instrumentação não faz nada.

As contagens são agrupadas em faixas, como no AFL (1, 2, 3, 4-7, 8-15, 16-31, 32-127, 128+). Passar para outra faixa conta como cobertura nova.

O alvo pode ser instrumentado de duas formas:

- **pelo GCC**: `-fsanitize-coverage=trace-pc` faz o compilador chamar `__sanitizer_cov_trace_pc` em cada bloco básico;
- **à mão**: chamadas a `instrument_basic_block(id)`.

`coverage_instrumentation.asm` é um rascunho antigo em Assembly. Ele não é compilado nem usado.

## Interface gráfica

A janela de estatísticas vive em uma thread própria, porque o Windows entrega as mensagens de uma janela à thread que a criou. O botão Stop sinaliza um evento que interrompe até um alvo em execução. A thread do fuzzer termina sozinha e avisa a janela principal.
