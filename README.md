> [Versão em Português](README.pt-BR.md)

# Kheiron v2.1.0 — High-Performance Single-Header C99 CSPRNG with AVX2 Vectorization

[![CI](https://github.com/cainamatera/kheiron/actions/workflows/ci.yml/badge.svg)](https://github.com/cainamatera/kheiron/actions/workflows/ci.yml)
[![OpenSSF Best Practices](https://www.bestpractices.dev/projects/16676/badge)](https://www.bestpractices.dev/projects/16676)
[![OpenSSF Scorecard](https://api.scorecard.dev/projects/github.com/cainamatera/kheiron/badge)](https://scorecard.dev/viewer/?uri=github.com/cainamatera/kheiron)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Live Playground](https://img.shields.io/badge/Live%20Playground-WebAssembly-654ff0.svg)](https://cainamatera.github.io/kheiron/)

**Kheiron** is a single-header Cryptographically Secure Pseudo-Random Number Generator (CSPRNG) written in C99/C11 with zero third-party dependencies. It is built on the 20-round **ChaCha20** stream cipher (block function verified against **RFC 8439**; stream generator uses a 64-bit block counter and 64-bit nonce layout) with **8-block parallel AVX2 vectorization (~2.5 GB/s)**, runtime CPUID dispatch, and a portable scalar fallback.

> Try it directly in your browser (no install or build required): **[Live WebAssembly Playground](https://cainamatera.github.io/kheiron/)**

---

## Key Features

- **8-Block Parallel AVX2 Engine**: Processes 512 bytes per iteration using 16 `__m256i` registers on compatible `x86_64` CPUs, with safe unaligned load/store operations.
- **Dynamic CPUID Dispatch**: Automatically detects AVX2 support at runtime via `__builtin_cpu_supports("avx2")` and falls back seamlessly to portable scalar execution.
- **Periodic Rekeying (Backtracking Resistance)**: Automatic key rotation every 1 MB of generated output (`kheiron_rotate_key`), preventing backtracking of prior outputs even if internal state is later compromised.
- **Fail-Closed OS Entropy**: Strict reliance on OS CSPRNGs (`getrandom`, `/dev/urandom`, `arc4random_buf`, `BCryptGenRandom`). Initialization and reseed return `-1` on OS entropy failure; convenience value APIs (`kheiron_u32`, `kheiron_u64`, `kheiron_range_u64`, `kheiron_uniform_double`, `kheiron_uniform_float`) call `abort()` if initialization or generation fails. Defining `KHEIRON_NO_OS_ENTROPY` is strictly experimental/non-cryptographic for bare-metal or nostd environments.
- **Unbiased Sampling**: Daniel Lemire's 128-bit multiplication rejection sampling (`__uint128_t`) for modulo-bias-free integers and exact IEEE 754 mantissa mapping (`[0.0, 1.0)`).
- **DSE-Resistant Memory Sanitization**: `kheiron_secure_wipe` uses `volatile` writes and compiler memory barriers (`SecureZeroMemory` on MSVC) to prevent Dead Store Elimination under `-O2`/`-O3`.
- **Fork Resilience & Lock-Free TLS**: `pthread_atfork` child reseed handlers and thread-local global state (`KHEIRON_THREAD_LOCAL`) plus explicit `kheiron_ctx_t` contexts.
- **Empirical Statistical Validation**: Verified with PractRand v0.94 up to 1 TiB (`2^40` bytes) with zero anomalies across all 397 tests, validating statistical uniformity and absence of implementation bugs. See [docs/statistical_validation.md](docs/statistical_validation.md).

---

## Performance & Footprint

Measured on Linux `x86_64` (AVX2 enabled, with automatic 1 MB rekeying active):

| Metric | Kheiron v2.0.1 (baseline) |
| :--- | :---: |
| **Small-Chunk Latency (64 B)** | **~455 MB/s** |
| **Continuous Vector Throughput (1 KB)** | **~2,518 MB/s** |
| **Static Binary Footprint** | **~35 KB** |
| **Third-Party Dependencies** | **0 (Zero)** (links only `libm` and `pthread` on POSIX, `bcrypt` on Windows) |

---

## Supported Platforms & Compilers

- **Compilers**: GCC and Clang (`-std=c99` and `-std=c11`) on 64-bit targets (`x86_64`, `arm64`). Uses `__uint128_t` and `__builtin_clz`.
- **Operating Systems**: Linux, macOS (Darwin), and Windows (MinGW-w64).

---

## Quickstart & Integration

In **exactly one** `.c` translation unit, define `KHEIRON_IMPLEMENTATION` before including the header:

```c
#define KHEIRON_IMPLEMENTATION
#include "kheiron.h"
```

In all other `.c` files, simply include `"kheiron.h"`. To emit all routines as `static inline` without exporting global symbols (useful for multi-module isolation), define `KHEIRON_STATIC` before `#include "kheiron.h"`.

### Complete Example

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

Compile cleanly with C99:

```bash
gcc -std=c99 -O2 -Wall -Wextra -Wpedantic -Werror example.c -o example -lm -pthread
```

---

## API Reference

### Initialization & Explicit Contexts

| Function | Description |
| :--- | :--- |
| `int kheiron_init(void)` | Explicitly initializes the thread-local global state and runs BIST (`0` on success, `-1` on failure). |
| `int kheiron_selftest(void)` | Runs the built-in self-test (RFC 8439 ChaCha20 block vector + `kheiron_secure_wipe` check; returns `0`, `-1`, or `-2`). |
| `int kheiron_ctx_init(kheiron_ctx_t *ctx, const void *seed, size_t seed_len)` | Initializes an explicit context from a caller-provided seed or fail-closed OS entropy (`0` on success, `-1` on failure). |
| `int kheiron_ctx_fill(kheiron_ctx_t *ctx, void *buf, size_t len)` | Fills `buf` with `len` bytes using `ctx` (`0` on success, `-1` on invalid arguments). |
| `void kheiron_ctx_wipe(kheiron_ctx_t *ctx)` | Securely wipes all internal key/nonce/counter state of `ctx`. |
| `int kheiron_derive(kheiron_ctx_t *ctx, void *out, size_t out_len, const void *info, size_t info_len)` | Derives domain-separated output bytes from `ctx` without mutating `ctx` (`0` on success, `-1` on failure). |

### Global Generation & Utilities

| Function | Description |
| :--- | :--- |
| `int kheiron_fill(void *buf, size_t len)` | Fills `buf` with `len` bytes using the thread-local global context (`0` on success, `-1` on failure). |
| `int kheiron_reseed(const void *user_entropy, size_t len)` | Mixes caller entropy with fresh OS entropy into the thread-local state (`0` on success, `-1` on failure). |
| `uint32_t kheiron_u32(void)` / `uint64_t kheiron_u64(void)` | Returns a uniform 32-bit or 64-bit unsigned integer (calls `abort()` on entropy/BIST failure). |
| `uint64_t kheiron_range_u64(uint64_t min, uint64_t max)` | Unbiased uniform integer in `[min, max]` using Lemire's 128-bit method (calls `abort()` on failure). |
| `double kheiron_uniform_double(void)` | Unbiased IEEE 754 `double` in `[0.0, 1.0)` (53-bit mantissa; calls `abort()` on failure). |
| `float kheiron_uniform_float(void)` | Unbiased IEEE 754 `float` in `[0.0f, 1.0f)` (24-bit mantissa; calls `abort()` on failure). |
| `int kheiron_string(char *dest, size_t len, const char *charset)` | Generates `len` characters from `charset` plus `\0` (requires `dest` of at least `len + 1` bytes; returns `0` or `-1`). |
| `int kheiron_shuffle(void *base, size_t nmemb, size_t size)` | Unbiased Fisher-Yates shuffle (`0` on success, `-1` on invalid arguments). |
| `double kheiron_gaussian(double mean, double stddev)` | Normal distribution sample via Marsaglia polar method. |

### Security Primitives

| Function | Description |
| :--- | :--- |
| `void kheiron_secure_wipe(void *v, size_t n)` | DSE-resistant memory zeroization using `volatile` writes and compiler barriers. |
| `int kheiron_os_entropy(void *buf, size_t len)` | Reads `len` bytes directly from the OS CSPRNG (`0` on success, `-1` on failure). |
| `int kheiron_consttime_cmp(const void *a, const void *b, size_t len)` | Constant-time buffer comparison (`0` if equal, `1` if different, `-1` on invalid arguments). |
| `uint32_t kheiron_consttime_select_u32(uint32_t mask, uint32_t a, uint32_t b)` | Branchless constant-time selection (`(mask & a) \| (~mask & b)`). |
| `uint64_t kheiron_rdtsc(void)` / `uint64_t kheiron_jitter_sample(void)` | Hardware cycle counter and timing jitter sampling helpers. |

---

## Threat Model & Audit Status

- **Audit Status**: Kheiron has **not** undergone a formal third-party cryptographic audit.
- **In Scope**: Protection against weak/uninitialized state (fail-closed OS entropy + BIST), modulo bias, Dead Store Elimination on key material, basic timing side-channels in `kheiron_consttime_cmp`, and state cloning across POSIX `fork()`.
- **Out of Scope**: Physical side-channels (power/EM), VM snapshot/cloning, direct `clone()` syscalls bypassing `pthread_atfork`, and `KHEIRON_NO_OS_ENTROPY` mode.

---

## Build & Test Commands

| Command | Description |
| :--- | :--- |
| `make check` | Runs the full unit, RFC 8439, BIST, and fork-resilience test suite. |
| `make quick` | Runs fast smoke tests for rapid iteration. |
| `make bench` | Builds and executes the throughput/latency benchmark suite. |
| `make stream` | Builds `bin/kheiron_stream` for external statistical test batteries (PractRand/TestU01). |
| `make sanitizer` | Compiles and runs tests under ASan + UBSan (`-fsanitize=address,undefined`). |
| `clang -fsanitize=fuzzer,address,undefined -I. fuzz/fuzz_kheiron.c -o fuzz_kheiron -lm -pthread` | Builds the continuous fuzzing harness (also executed in CI via `.github/workflows/fuzz.yml`). |
| `make clean` | Removes all compiled binaries and build artifacts. |

---

## Governance & Documentation

- [LICENSE](LICENSE) — MIT License
- [SECURITY.md](SECURITY.md) — Vulnerability Disclosure Policy & Supported Versions
- [BENCHMARK.md](BENCHMARK.md) — Formal Comparative Benchmark Methodology
- [docs/statistical_validation.md](docs/statistical_validation.md) — PractRand v0.94 Statistical Validation (16 GB & 1 TB)
