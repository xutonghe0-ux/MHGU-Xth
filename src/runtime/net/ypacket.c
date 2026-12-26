#include "ypacket.h"

#ifdef _WIN32
#include <winsock2.h>
#else
#include <arpa/inet.h>
#include <endian.h>
#endif
#include <stdlib.h>
#include <string.h>

#ifndef htonll
static uint64_t htonll(uint64_t x) {
    return ((1 == htonl(1)) ? x : ((uint64_t)htonl((uint32_t)(x & 0xFFFFFFFFu)) << 32) | htonl((uint32_t)(x >> 32)));
}
#endif
#ifndef ntohll
static uint64_t ntohll(uint64_t x) {
    return ((1 == ntohl(1)) ? x : ((uint64_t)ntohl((uint32_t)(x & 0xFFFFFFFFu)) << 32) | ntohl((uint32_t)(x >> 32)));
}
#endif

static void grow(YPacket *p, uint32_t need) {
    if (need <= p->cap) return;
    uint32_t cap = p->cap ? p->cap : 128;
    while (cap < need) cap *= 2;
    uint8_t *nb = (uint8_t *)realloc(p->buf, cap);
    if (!nb) { p->ok = false; return; }
    p->buf = nb;
    p->cap = cap;
}

void yp_init(YPacket *p) {
    memset(p, 0, sizeof *p);
    p->ok = true;
}

void yp_free(YPacket *p) {
    free(p->buf);
    p->buf = NULL;
    p->cap = p->len = p->pos = 0;
    p->ok = true;
}

const void *yp_data(const YPacket *p) { return p->buf; }
uint32_t yp_size(const YPacket *p) { return p->len; }
bool yp_ok(const YPacket *p) { return p->ok; }

void yp_w8(YPacket *p, uint8_t v) {
    grow(p, p->len + 1);
    if (!p->ok) return;
    p->buf[p->len++] = v;
}

void yp_w16(YPacket *p, uint16_t v) {
    uint16_t n = htons(v);
    yp_bytes(p, &n, 2);
}

void yp_w32(YPacket *p, uint32_t v) {
    uint32_t n = htonl(v);
    yp_bytes(p, &n, 4);
}

void yp_w64(YPacket *p, uint64_t v) {
    uint64_t n = htonll(v);
    yp_bytes(p, &n, 8);
}

void yp_bytes(YPacket *p, const void *data, uint32_t n) {
    if (!data || n == 0) return;
    grow(p, p->len + n);
    if (!p->ok) return;
    memcpy(p->buf + p->len, data, n);
    p->len += n;
}

void yp_str(YPacket *p, const char *s) {
    uint32_t n = s ? (uint32_t)strlen(s) : 0;
    yp_w32(p, n);
    yp_bytes(p, s, n);
}

void yp_ip4(YPacket *p, const uint8_t ip[4]) {
    yp_bytes(p, ip, 4);
}

uint8_t yp_r8(YPacket *p) {
    if (!p->ok || p->pos + 1 > p->len) { p->ok = false; return 0; }
    return p->buf[p->pos++];
}

uint16_t yp_r16(YPacket *p) {
    uint16_t v = 0;
    if (yp_rbytes(p, &v, 2) != 2) return 0;
    return ntohs(v);
}

uint32_t yp_r32(YPacket *p) {
    uint32_t v = 0;
    if (yp_rbytes(p, &v, 4) != 4) return 0;
    return ntohl(v);
}

uint64_t yp_r64(YPacket *p) {
    uint64_t v = 0;
    if (yp_rbytes(p, &v, 8) != 8) return 0;
    return ntohll(v);
}

uint32_t yp_rbytes(YPacket *p, void *out, uint32_t n) {
    if (!p->ok || p->pos + n > p->len) { p->ok = false; return 0; }
    if (out && n) memcpy(out, p->buf + p->pos, n);
    p->pos += n;
    return n;
}

uint32_t yp_rstr(YPacket *p, char *out, uint32_t out_cap) {
    uint32_t n = yp_r32(p);
    if (!p->ok) return 0;
    if (n > p->len - p->pos) { p->ok = false; return 0; }
    uint32_t copy = n;
    if (out && out_cap) {
        if (copy > out_cap - 1) copy = out_cap - 1;
        memcpy(out, p->buf + p->pos, copy);
        out[copy] = '\0';
    }
    p->pos += n;
    return n;
}

void yp_skip(YPacket *p, uint32_t n) {
    if (!p->ok || p->pos + n > p->len) { p->ok = false; return; }
    p->pos += n;
}
