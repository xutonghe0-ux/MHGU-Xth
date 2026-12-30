// Isolated virtual socket tables: a_vsock.c, r_vsock.c, n_vsock.c.

#include "net.h"
#include "ldn_mod.h"
extern int network_backend(void);
#define DECLARE(N) \
int N##_vsock_host_open_udp(uint16_t, uint16_t *); \
int N##_vsock_host_sendto(int, const void *, uint32_t, uint32_t, uint16_t); \
int N##_vsock_host_recvfrom(int, void *, uint32_t, uint32_t *, uint16_t *); \
void N##_vsock_host_close(int);
DECLARE(a)
DECLARE(r)
DECLARE(n)
#undef DECLARE
static int (*const open_udp[])(uint16_t, uint16_t *) = {a_vsock_host_open_udp,r_vsock_host_open_udp,n_vsock_host_open_udp};
static int (*const send_udp[])(int,const void *,uint32_t,uint32_t,uint16_t) = {a_vsock_host_sendto,r_vsock_host_sendto,n_vsock_host_sendto};
static int (*const recv_udp[])(int,void *,uint32_t,uint32_t *,uint16_t *) = {a_vsock_host_recvfrom,r_vsock_host_recvfrom,n_vsock_host_recvfrom};
static void (*const close_udp[])(int) = {a_vsock_host_close,r_vsock_host_close,n_vsock_host_close};
int vsock_host_open_udp(uint16_t port, uint16_t *out_port) {
    unsigned backend = network_backend();
    if (backend >= 3) return -1;
    int fd = open_udp[backend](port, out_port);
    return fd < 0 ? fd : fd * 4 + backend;
}
int vsock_host_sendto(int fd, const void *data, uint32_t len, uint32_t ip, uint16_t port) {
    return fd < 0 || (fd & 3) >= 3 ? -1 : send_udp[fd & 3](fd / 4,data,len,ip,port);
}
int vsock_host_recvfrom(int fd, void *buf, uint32_t max, uint32_t *ip, uint16_t *port) {
    return fd < 0 || (fd & 3) >= 3 ? -1 : recv_udp[fd & 3](fd / 4,buf,max,ip,port);
}
void vsock_host_close(int fd) {
    if (fd >= 0 && (fd & 3) < 3) close_udp[fd & 3](fd / 4);
}
