#define KHEIRON_IMPLEMENTATION
#include "../kheiron.h"
#include <stddef.h>
#include <stdint.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    kheiron_ctx_t ctx;
    if (kheiron_ctx_init(&ctx, data, size) != 0) {
        return 0;
    }

    size_t out_len = (size > 0) ? ((size_t)data[0] % 256U) + 1U : 32U;
    uint8_t out[256];
    if (kheiron_ctx_fill(&ctx, out, out_len) != 0) {
        kheiron_ctx_wipe(&ctx);
        return 0;
    }

    if (size > 0) {
        uint8_t derived[64];
        if (kheiron_derive(&ctx, derived, sizeof(derived), data, size) == 0) {
            (void)kheiron_consttime_cmp(out, derived, out_len < sizeof(derived) ? out_len : sizeof(derived));
        }
        kheiron_secure_wipe(derived, sizeof(derived));
    }

    uint8_t shuffle_buf[64];
    size_t count = size < sizeof(shuffle_buf) ? size : sizeof(shuffle_buf);
    if (count > 1) {
        for (size_t i = 0; i < count; i++) {
            shuffle_buf[i] = data[i];
        }
        (void)kheiron_shuffle(shuffle_buf, count, sizeof(uint8_t));
        kheiron_secure_wipe(shuffle_buf, sizeof(shuffle_buf));
    }

    char str_buf[65];
    const char charset[] = "abcdefghijklmnopqrstuvwxyz0123456789";
    size_t str_len = (size > 0) ? ((size_t)data[0] % 64U) + 1U : 16U;
    (void)kheiron_string(str_buf, str_len, charset);
    kheiron_secure_wipe(str_buf, sizeof(str_buf));

    kheiron_ctx_wipe(&ctx);
    kheiron_secure_wipe(out, sizeof(out));
    return 0;
}

