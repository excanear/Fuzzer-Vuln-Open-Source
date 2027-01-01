# FuzzerVuln - Coverage-Guided Fuzzer

[![build](https://github.com/excanear/Fuzzer-Vuln-Open-Source/actions/workflows/build.yml/badge.svg)](https://github.com/excanear/Fuzzer-Vuln-Open-Source/actions/workflows/build.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![C++](https://img.shields.io/badge/C%2B%2B-17-blue)](https://en.wikipedia.org/wiki/C%2B%2B17)
![Windows](https://img.shields.io/badge/platform-Windows-blue)

Um fuzzer guiado por cobertura para Windows, inspirado no American Fuzzy Lop (AFL) e escrito em C++17 e C. Ele executa um programa milhares de vezes com entradas modificadas, descobre quais delas alcançam código novo e guarda as que fazem o programa travar ou quebrar.

- **Guiado por cobertura**: entradas que alcançam código novo entram no corpus e viram base para as próximas
- **Busca sistemática e aleatória**: testa cada valor em cada byte e alterna com 6 mutadores
- **Crashes e travamentos separados**: cada falha é salva uma vez por caminho de execução
- **Retomável e reproduzível**: continua de onde parou e repete uma sessão com `--seed`
- **Linha de comando e interface gráfica**

## Instalação

Requer Windows 10/11 (64 bits).

### Opção 1: baixar pronto

1. Baixe o `.zip` da [versão mais recente](https://github.com/excanear/Fuzzer-Vuln-Open-Source/releases/latest)
2. Extraia e abra um terminal na pasta `FuzzerVuln`
3. Siga o [uso rápido](#uso-rápido)

Os executáveis não são assinados, então o Windows pode pedir confirmação para abri-los.

### Opção 2: compilar

Necessária para testar os seus programas [com cobertura](#com-cobertura-recomendado). Requer Git e o compilador MinGW-w64 (GCC).

```powershell
# 1. Instale o compilador e abra um terminal novo
winget install BrechtSanders.WinLibs.POSIX.UCRT

# 2. Clone e entre na pasta do projeto
git clone https://github.com/excanear/Fuzzer-Vuln-Open-Source.git
cd "Fuzzer-Vuln-Open-Source\Fuzzer Vuln"

# 3. Compile
.\build.bat
```

Se o GCC não estiver no PATH, indique a pasta antes de compilar: `$env:GCC_PATH = "C:\mingw64\bin"`.

O build gera:

| Arquivo | O que é |
|---|---|
| `fuzzer_engine.exe` | Fuzzer de linha de comando |
| `gui_app.exe` | Fuzzer com interface gráfica |
| `example_target.exe` | Alvo de exemplo, instrumentado à mão |
| `auto_target.exe` | Alvo de exemplo, instrumentado pelo GCC |

Os executáveis não dependem das DLLs do MinGW.

## Uso rápido

O alvo de exemplo quebra quando a entrada começa com `ABCD`. Partindo de `Hello World`, o fuzzer precisa descobrir isso sozinho:

```powershell
.\fuzzer_engine.exe .\example_target.exe corpus --stop-on-crash
```

```
Random seed: 11 (repeat with --seed)
Execs/sec: 54 | Total: 1412 | Coverage: 4 | Crashes: 1 | Hangs: 0 | Corpus: 4
Finished: 1412 executions, 1 crashes, 0 hangs.
```

Os números variam. Costuma levar menos de um minuto. Para confirmar, rode o alvo com a entrada salva:

```powershell
Get-ChildItem corpus\crashes
Format-Hex (Get-ChildItem corpus\crashes)[0].FullName
.\example_target.exe (Get-ChildItem corpus\crashes)[0].FullName
```

## Linha de comando

```
fuzzer_engine.exe <target> [corpus_dir] [opções]
```

| Opção | Efeito |
|---|---|
| `--timeout <ms>` | Tempo limite por execução (padrão: 5000) |
| `--max-execs <n>` | Para depois de n execuções (0 = sem limite) |
| `--stop-on-crash` | Para no primeiro crash |
| `--seed <n>` | Repete a sequência aleatória de uma sessão anterior |
| `--config <arquivo>` | Arquivo de configuração (padrão: `fuzzer_config.ini`, se existir) |
| `--gui` | Mostra as estatísticas em uma janela |
| `--dry-run` | Gera entradas sem executar o alvo |

Sem limite definido, ele roda até você apertar **Ctrl+C**. Ao rodar de novo com o mesmo corpus, continua de onde parou.

## Interface gráfica

1. Execute `.\gui_app.exe`
2. Em **Target Executable**, escolha o programa a testar
3. Em **Corpus Directory**, escolha a pasta do corpus
4. Ajuste o **Timeout** e, se quiser, marque **Dry Run**
5. Clique em **Start Fuzzing**. As estatísticas abrem em outra janela
6. Clique em **Stop** para encerrar e ver o resumo

## Testando o seu programa

O alvo precisa receber o caminho de um arquivo como primeiro argumento, ler esse arquivo e terminar.

```c
// target.c
#include <stdio.h>

int main(int argc, char *argv[]) {
    if (argc < 2) return 0;
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 1;

    char buf[100] = {0};
    fread(buf, 1, sizeof(buf), f);
    fclose(f);

    if (buf[0] == 'A' && buf[1] == 'B' && buf[2] == 'C')
        *(volatile int*)0 = 0; // Crash intencional
    return 0;
}
```

### Com cobertura (recomendado)

Compile com a instrumentação do GCC e inclua o objeto gerado pelo `build.bat` (não vem no `.zip`). Não é preciso mudar o código:

```powershell
gcc -fsanitize-coverage=trace-pc -o target.exe target.c build\c_instrumentation.o
.\fuzzer_engine.exe .\target.exe meu_corpus
```

Com outro compilador, marque os blocos à mão com `init_instrumentation()` e `instrument_basic_block(id)`, como em [`example_target.c`](Fuzzer%20Vuln/example_target.c).

### Sem cobertura

Qualquer `.exe` pode ser testado, mas `Coverage` fica em 0 e a busca é cega: o fuzzer não sabe quais entradas chegaram mais longe.

## Corpus

```
corpus/
├── seeds/     # Suas entradas iniciais (até 64 KB cada)
├── queue/     # Entradas que descobriram código novo
├── crashes/   # Entradas que quebram o alvo
└── hangs/     # Entradas que estouram o tempo limite
```

Coloque em `seeds/` exemplos pequenos e válidos do formato que o seu programa lê. Sem nenhum, o fuzzer começa com `Hello World`. As outras pastas são criadas automaticamente.

A cada 1000 execuções, o corpus em memória é reduzido à menor entrada para cada trecho de cobertura. Os arquivos em disco não são apagados.

## Crashes

O Windows informa uma exceção não tratada como código de saída do processo. Códigos de saída comuns, como `1`, não contam como crash.

| Nome do arquivo começa com | Significado |
|---|---|
| `crash_access_violation_c0000005` | Acesso inválido à memória |
| `crash_division_by_zero_c0000094` | Divisão por zero |
| `crash_stack_overflow_c00000fd` | Estouro de pilha |
| `crash_invalid_instruction_c000001d` | Instrução inválida |
| `crash_heap_corruption_c0000374` | Heap corrompido |
| `crash_abort_or_stack_overrun_c0000409` | `abort()` ou proteção de pilha |

O final do nome identifica o caminho de execução. Sem cobertura, só o primeiro crash de cada tipo é salvo.

## Configuração

O `fuzzer_config.ini` é lido da pasta em que o fuzzer é iniciado:

```ini
[General]
TimeoutMs = 5000
; 0 = sem limite
MaxExecs = 0
```

O [arquivo incluído](Fuzzer%20Vuln/fuzzer_config.ini) mostra todas as opções:

| Chave | Efeito |
|---|---|
| `General.TimeoutMs` | Tempo limite por execução |
| `General.MaxExecs` | Limite de execuções |
| `Mutators.EnableDictionary` | Liga o mutador de dicionário |
| `Mutators.DictionaryFile` | Arquivo com uma palavra por linha |
| `UI.UpdateInterval` | Execuções entre atualizações da tela |

Variáveis de ambiente: `FUZZER_CORPUS_DIR` e `FUZZER_TIMEOUT`. A linha de comando tem prioridade, depois as variáveis, depois o `.ini`.

Um dicionário com as palavras-chave do formato testado ajuda muito. Edite o `dict.txt`.

## Novo mutador

1. Crie `src/mutators/my_mutator.c`:

```c
#include "mutator_api.h"

static void my_mutate(input_t *input, void *context) {
    (void)context;
    if (input->size > 0)
        input->data[fuzz_rand((uint32_t)input->size)] = 0xFF;
}

void init_my_mutator(void) {
    register_mutator("my_mutator", my_mutate, NULL);
}
```

2. Em `src/mutators/mutator_api.c`, declare `init_my_mutator` e chame-a em `init_mutators`.
3. Compile de novo. Para o CMake, inclua o arquivo em `src/CMakeLists.txt`.

Para mudar o tamanho da entrada, use `input_insert` ou `realloc` em `input->data`.

## Desenvolvimento

```powershell
mingw32-make          # o mesmo que build.bat, só recompila o que mudou
mingw32-make test     # testes unitários e de ponta a ponta
```

Também compila com Visual Studio e CMake (sem o `auto_target`, que depende do GCC):

```powershell
cmake -S . -B build-cmake
cmake --build build-cmake --config Release
ctest --test-dir build-cmake -C Release
```

O funcionamento interno está em [docs/architecture.md](Fuzzer%20Vuln/docs/architecture.md).

## Limitações

- Só Windows x86_64
- Uma execução por vez, e cada uma cria um processo: dezenas de execuções por segundo são normais
- A entrada é sempre um arquivo; não há suporte a stdin ou rede
- A cobertura exige recompilar o alvo
- Caminhos com caracteres fora da página de código do Windows podem não funcionar

## Contribuição

Abra uma issue ou um pull request. Rode `mingw32-make test` antes e inclua testes para o que mudar.

## Licença

[MIT](LICENSE)

---

Projeto educacional e de pesquisa. Use apenas em programas que você tem permissão para testar.
