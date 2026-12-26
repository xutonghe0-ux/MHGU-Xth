#ifndef UPDATER_H
#define UPDATER_H

#include <stdint.h>
#include <stddef.h>

typedef struct Sha256 {
    uint32_t h[8];
    size_t len;
    uint8_t buf[64];
} Sha256;

void sha256_init(Sha256 *s);
void sha256_update(Sha256 *s, const void *data, size_t size);
void sha256_hex(Sha256 *s, char out[65]);

#endif /* UPDATER_H */
