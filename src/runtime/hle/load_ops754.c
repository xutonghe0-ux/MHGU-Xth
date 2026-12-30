#include "load_ops754.h"
#if defined(__aarch64__)
#include <arm_neon.h>
#endif

uint32_t adler_bytes754(uint32_t adler, const uint8_t *p, uint32_t len) {
    uint32_t a = adler & 0xffff, b = adler >> 16;
    while (len) {
        uint32_t n = len < 5552 ? len : 5552;
        len -= n;
        for (; n >= 16; n -= 16, p += 16) {
#if defined(__aarch64__)
            static const uint8_t weights[16] = {16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1};
            uint8x16_t bytes = vld1q_u8(p), weight = vld1q_u8(weights);
            uint16x8_t weighted = vaddq_u16(vmull_u8(vget_low_u8(bytes), vget_low_u8(weight)),
                                         vmull_u8(vget_high_u8(bytes), vget_high_u8(weight)));
            b += (a << 4) + vaddlvq_u16(weighted);
            a += vaddlvq_u8(bytes);
#else
            for (int i = 0; i < 16; ++i) a += p[i], b += a;
#endif
        }
        while (n--) a += *p++, b += a;
        a %= 65521; b %= 65521;
    }
    return b << 16 | a;
}
