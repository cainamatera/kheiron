> [English Version](README.md)

# Kheiron v2.1.0 — CSPRNG Single-Header C99 de Alta Performance com Vetorização AVX2

[![CI](https://github.com/cainamatera/kheiron/actions/workflows/ci.yml/badge.svg)](https://github.com/cainamatera/kheiron/actions/workflows/ci.yml)
[![OpenSSF Best Practices](https://www.bestpractices.dev/projects/16676/badge)](https://www.bestpractices.dev/projects/16676)
[![OpenSSF Scorecard](https://api.scorecard.dev/projects/github.com/cainamatera/kheiron/badge)](https://scorecard.dev/viewer/?uri=github.com/cainamatera/kheiron)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Live Playground](https://img.shields.io/badge/Live%20Playground-WebAssembly-654ff0.svg)](https://cainamatera.github.io/kheiron/)

O **Kheiron** é um Gerador de Números Pseudo-Aleatórios Criptograficamente Seguro (CSPRNG) *single-header* em C99/C11 sem dependências de terceiros. É construído sobre a cifra de fluxo **ChaCha20** de 20 rounds (função de bloco verificada contra **RFC 8439**; gerador de fluxo com contador de 64 bits e nonce de 64 bits) com **vetorização paralela AVX2 de 8 blocos (~2,5 GB/s)**, despacho dinâmico via CPUID em runtime e fallback escalar portátil.

> Teste direto no navegador (sem instalar ou compilar nada): **[Playground Interativo em WebAssembly](https://cainamatera.github.io/kheiron/)**

---

## Recursos Principais

- **Motor Vetorial AVX2 de 8 Blocos Paralelos**: Processa 512 bytes por iteração usando 16 registradores `__m256i` em CPUs `x86_64` compatíveis, com operações seguras de leitura/escrita desalinhadas.
- **Despacho Dinâmico via CPUID**: Detecta suporte a AVX2 automaticamente em tempo de execução via `__builtin_cpu_supports("avx2")` e alterna de forma transparente para execução escalar portátil.
- **Rekeying Periódico (Backtracking Resistance)**: Rotação automática de chave a cada 1 MB de saída gerada (`kheiron_rotate_key`), impedindo recuperação de saídas anteriores mesmo se o estado interno for comprometido posteriormente.
- **Entropia Fail-Closed do SO**: Dependência estrita dos CSPRNGs do sistema operacional (`getrandom`, `/dev/urandom`, `arc4random_buf`, `BCryptGenRandom`). Inicialização e reseed retornam `-1` em falha; funções de conveniência (`kheiron_u32`, `kheiron_u64`, `kheiron_range_u64`, `kheiron_uniform_double`, `kheiron_uniform_float`) chamam `abort()` se a inicialização ou geração falhar. O modo `KHEIRON_NO_OS_ENTROPY` é estritamente experimental/não-criptográfico para ambientes sem SO.
- **Amostragem Sem Viés**: Método de rejeição por multiplicação de 128 bits de Daniel Lemire (`__uint128_t`) para inteiros sem *modulo bias* e mapeamento exato de mantissa IEEE 754 (`[0.0, 1.0)`).
- **Sanitização de Memória Resistente a DSE**: `kheiron_secure_wipe` utiliza escritas `volatile` e barreiras de memória do compilador (`SecureZeroMemory` no MSVC) para impedir *Dead Store Elimination* sob `-O2`/`-O3`.
- **Resiliência a Fork e TLS Lock-Free**: Handlers `pthread_atfork` para reseed no processo filho e estado global thread-local (`KHEIRON_THREAD_LOCAL`) além de contextos explícitos `kheiron_ctx_t`.
- **Validação Estatística Empírica**: Verificado com PractRand v0.94 até 1 TiB (`2^40` bytes) com zero anomalias em todos os 397 testes, validando uniformidade estatística e ausência de bugs de implementação. Veja [docs/statistical_validation.md](docs/statistical_validation.md).

---

## Performance e Pegada Binária

Medido em Linux `x86_64` (AVX2 habilitado, com rotação automática a cada 1 MB):

| Métrica | Kheiron v2.0.1 (baseline) |
| :--- | :---: |
| **Latência de Blocos Pequenos (64 B)** | **~455 MB/s** |
| **Throughput Vetorial Contínuo (1 KB)** | **~2.518 MB/s** |
| **Pegada Binária Estática** | **~35 KB** |
| **Dependências de Terceiros** | **0 (Zero)** (apenas `libm` e `pthread` em POSIX, `bcrypt` no Windows) |

---

## Plataformas e Compiladores Suportados

- **Compiladores**: GCC e Clang (`-std=c99` e `-std=c11`) em alvos 64-bit (`x86_64`, `arm64`). Utiliza `__uint128_t` e `__builtin_clz`.
- **Sistemas Operacionais**: Linux, macOS (Darwin) e Windows (MinGW-w64).

---

## Quickstart e Integração

Em **exatamente uma** unidade de tradução `.c`, defina `KHEIRON_IMPLEMENTATION` antes de incluir o cabeçalho:

```c
#define KHEIRON_IMPLEMENTATION
#include "kheiron.h"
```

Nos demais arquivos `.c`, apenas inclua `"kheiron.h"`. Para emitir todas as rotinas como `static inline` sem exportar símbolos globais (ideal para isolamento entre múltiplos módulos), defina `KHEIRON_STATIC` antes de `#include "kheiron.h"`.

### Exemplo Completo

```c
#define KHEIRON_IMPLEMENTATION
#include "kheiron.h"
#include <stdio.h>

int main(void) {
    uint8_t key[32];
    if (kheiron_fill(key, sizeof(key)) != 0) {
        return 1;
    }

    uint64_t roll = kheiron_range_u64(1, 6);
    double unit = kheiron_uniform_double();
    char token[17];
    const char charset[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    if (kheiron_string(token, 16, charset) != 0) {
        return 1;
    }

    printf("Roll: %llu | Uniform: %.8f | Token: %s\n",
           (unsigned long long)roll, unit, token);

    kheiron_secure_wipe(key, sizeof(key));
    return 0;
}
```

Compile de forma limpa com C99:

```bash
gcc -std=c99 -O2 -Wall -Wextra -Wpedantic -Werror example.c -o example -lm -pthread
```

---

## Referência da API

### Inicialização e Contextos Explícitos

| Função | Descrição |
| :--- | :--- |
| `int kheiron_init(void)` | Inicializa explicitamente o estado global thread-local e executa o BIST (`0` em sucesso, `-1` em falha). |
| `int kheiron_selftest(void)` | Executa o auto-teste embutido (vetor RFC 8439 do bloco ChaCha20 + validação de `kheiron_secure_wipe`; retorna `0`, `-1` ou `-2`). |
| `int kheiron_ctx_init(kheiron_ctx_t *ctx, const void *seed, size_t seed_len)` | Inicializa um contexto explícito com semente fornecida ou entropia fail-closed do SO (`0` em sucesso, `-1` em falha). |
| `int kheiron_ctx_fill(kheiron_ctx_t *ctx, void *buf, size_t len)` | Preenche `buf` com `len` bytes usando `ctx` (`0` em sucesso, `-1` em argumentos inválidos). |
| `void kheiron_ctx_wipe(kheiron_ctx_t *ctx)` | Limpa de forma segura todo o estado interno de chave/nonce/contador de `ctx`. |
| `int kheiron_derive(kheiron_ctx_t *ctx, void *out, size_t out_len, const void *info, size_t info_len)` | Deriva bytes com separação de domínio a partir de `ctx` sem alterar `ctx` (`0` em sucesso, `-1` em falha). |

### Geração Global e Utilitários

| Função | Descrição |
| :--- | :--- |
| `int kheiron_fill(void *buf, size_t len)` | Preenche `buf` com `len` bytes usando o contexto global thread-local (`0` em sucesso, `-1` em falha). |
| `int kheiron_reseed(const void *user_entropy, size_t len)` | Mistura entropia do chamador com nova entropia do SO no estado thread-local (`0` em sucesso, `-1` em falha). |
| `uint32_t kheiron_u32(void)` / `uint64_t kheiron_u64(void)` | Retorna um inteiro sem sinal uniforme de 32 ou 64 bits (chama `abort()` em falha de entropia/BIST). |
| `uint64_t kheiron_range_u64(uint64_t min, uint64_t max)` | Inteiro uniforme sem viés em `[min, max]` usando o método de 128 bits de Lemire (chama `abort()` em falha). |
| `double kheiron_uniform_double(void)` | `double` IEEE 754 sem viés em `[0.0, 1.0)` (mantissa de 53 bits; chama `abort()` em falha). |
| `float kheiron_uniform_float(void)` | `float` IEEE 754 sem viés em `[0.0f, 1.0f)` (mantissa de 24 bits; chama `abort()` em falha). |
| `int kheiron_string(char *dest, size_t len, const char *charset)` | Gera `len` caracteres de `charset` mais `\0` (exige `dest` com ao menos `len + 1` bytes; retorna `0` ou `-1`). |
| `int kheiron_shuffle(void *base, size_t nmemb, size_t size)` | Embaralhamento Fisher-Yates sem viés (`0` em sucesso, `-1` em argumentos inválidos). |
| `double kheiron_gaussian(double mean, double stddev)` | Amostragem de distribuição normal via método polar de Marsaglia. |

### Primitivas de Segurança

| Função | Descrição |
| :--- | :--- |
| `void kheiron_secure_wipe(void *v, size_t n)` | Zeragem de memória resistente a DSE com escritas `volatile` e barreiras de compilador. |
| `int kheiron_os_entropy(void *buf, size_t len)` | Lê `len` bytes diretamente do CSPRNG do SO (`0` em sucesso, `-1` em falha). |
| `int kheiron_consttime_cmp(const void *a, const void *b, size_t len)` | Comparação de buffers em tempo constante (`0` se iguais, `1` se diferentes, `-1` em argumentos inválidos). |
| `uint32_t kheiron_consttime_select_u32(uint32_t mask, uint32_t a, uint32_t b)` | Seleção em tempo constante sem desvios (`(mask & a) \| (~mask & b)`). |
| `uint64_t kheiron_rdtsc(void)` / `uint64_t kheiron_jitter_sample(void)` | Leitura do contador de ciclos de hardware e amostragem de jitter de temporização. |

---

## Modelo de Ameaças e Status de Auditoria

- **Status de Auditoria**: O Kheiron **não** passou por auditoria criptográfica formal de terceiros.
- **No Escopo**: Proteção contra estado fraco/não inicializado (entropia fail-closed do SO + BIST), *modulo bias*, *Dead Store Elimination* em material de chave, canais laterais básicos de temporização em `kheiron_consttime_cmp` e clonagem de estado após `fork()` POSIX.
- **Fora do Escopo**: Canais laterais físicos (energia/EM), snapshots/clonagem de VM, syscalls `clone()` diretas que ignorem `pthread_atfork` e o modo `KHEIRON_NO_OS_ENTROPY`.

---

## Comandos de Build e Teste

| Comando | Descrição |
| :--- | :--- |
| `make check` | Executa a suíte completa de testes unitários, RFC 8439, BIST e resiliência a fork. |
| `make quick` | Executa testes rápidos de fumaça (*smoke tests*) para iteração ágil. |
| `make bench` | Compila e executa a suíte de benchmarks de vazão e latência. |
| `make stream` | Compila `bin/kheiron_stream` para baterias estatísticas externas (PractRand/TestU01). |
| `make sanitizer` | Compila e executa testes sob ASan + UBSan (`-fsanitize=address,undefined`). |
| `clang -fsanitize=fuzzer,address,undefined -I. fuzz/fuzz_kheiron.c -o fuzz_kheiron -lm -pthread` | Compila o alvo de fuzzing contínuo com libFuzzer (também executado no CI via `.github/workflows/fuzz.yml`). |
| `make clean` | Remove todos os binários compilados e artefatos de build. |

---

## Governança e Documentação

- [LICENSE](LICENSE) — Licença MIT
- [SECURITY.md](SECURITY.md) — Política de Divulgação de Vulnerabilidades e Versões Suportadas
- [BENCHMARK.pt-BR.md](BENCHMARK.pt-BR.md) — Metodologia Formal de Benchmark Comparativo
- [docs/statistical_validation.md](docs/statistical_validation.md) — Validação Estatística PractRand v0.94 (16 GB e 1 TB)
