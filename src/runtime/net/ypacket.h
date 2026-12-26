// eden/yuzu room Packet serialization, mirrored from eden src/network/packet.{h,cpp}.
// Integers > 8 bit go out in network byte order; strings/vectors are u32 length (network order) + bytes;
// an IPv4 address is four raw bytes. This is a plain-C, growable buffer used by the yuzu room client.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *buf;
    uint32_t cap, len, pos;
    bool ok;
} YPacket;

void yp_init(YPacket *p);
void yp_free(YPacket *p);
const void *yp_data(const YPacket *p);
uint32_t yp_size(const YPacket *p);
bool yp_ok(const YPacket *p);

// ---- write ----
void yp_w8(YPacket *p, uint8_t v);
void yp_w16(YPacket *p, uint16_t v);
void yp_w32(YPacket *p, uint32_t v);
void yp_w64(YPacket *p, uint64_t v);
void yp_bytes(YPacket *p, const void *data, uint32_t n);
void yp_str(YPacket *p, const char *s);          // u32 length + bytes (no NUL)
void yp_ip4(YPacket *p, const uint8_t ip[4]);   // four raw bytes

// ---- read ----
uint8_t yp_r8(YPacket *p);
uint16_t yp_r16(YPacket *p);
uint32_t yp_r32(YPacket *p);
uint64_t yp_r64(YPacket *p);
uint32_t yp_rbytes(YPacket *p, void *out, uint32_t n);
// Reads a u32-length string into out (NUL terminated), returns the byte count written (0 on error).
uint32_t yp_rstr(YPacket *p, char *out, uint32_t out_cap);
void yp_skip(YPacket *p, uint32_t n);
