#define KHEIRON_IMPLEMENTATION
#include "../kheiron.h"
#include <emscripten/emscripten.h>

EMSCRIPTEN_KEEPALIVE int wasm_selftest(void) {
    return kheiron_selftest();
}

EMSCRIPTEN_KEEPALIVE int wasm_fill(uint8_t *buf, size_t len) {
    return kheiron_fill(buf, len);
}

EMSCRIPTEN_KEEPALIVE int wasm_string(char *dest, size_t len, const char *charset) {
    return kheiron_string(dest, len, charset);
}

EMSCRIPTEN_KEEPALIVE uint32_t wasm_range_u32(uint32_t min, uint32_t max) {
    return (uint32_t)kheiron_range_u64((uint64_t)min, (uint64_t)max);
}

EMSCRIPTEN_KEEPALIVE double wasm_uniform_double(void) {
    return kheiron_uniform_double();
}

EMSCRIPTEN_KEEPALIVE double wasm_gaussian(double mean, double stddev) {
    return kheiron_gaussian(mean, stddev);
}
