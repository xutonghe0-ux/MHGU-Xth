#include <assert.h>
#include <stdio.h>
#include "../../runtime/net/backend_dispatch.c"
Config g_config;
static int last=-1,calls;
bool yuzu_active(void){return false;}
void a_ldn_initialize(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_finalize(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_get_state(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_get_reason(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_attach_event(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_get_network_info(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_get_ipv4(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_get_sec_param(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_get_net_config(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_open_ap(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_close_ap(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_create(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_create_private(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_destroy(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_set_advertise(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_set_accept(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_reject(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_open_station(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_close_station(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_scan(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_connect(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_connect2(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_connect_private(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_ldn_disconnect(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_initialize(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_finalize(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_errno(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_errno_c(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_set_errno_c(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_socket(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_socket_c(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_close(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_close_c(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_bind(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_bind_c(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_listen(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_accept(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_connect(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_connect_c(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_send(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_send_c(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_sendto(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_recv(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_recv_c(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_recvfrom(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_shutdown(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_poll(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_poll_c(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_fcntl(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_fcntl_c(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_setsockopt(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_setsockopt_c(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_getsockopt(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_getsockopt_c(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_getsockname(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_getsockname_c(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_getpeername(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_getpeername_c(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_getaddrinfo(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_freeaddrinfo(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_gethostbyname(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_gethostbyname_opt(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_cancel_handle(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
void a_sock_cancel(Cpu *c){last=0;calls++;c->r[0]=0x100+0;}
bool a_ldn_net_up(void){last=0;calls++;return 1;}
bool a_ldn_hosting(void){last=0;calls++;return 1;}
uint32_t a_ldn_own_ip(void){last=0;calls++;return 1;}
uint32_t a_ldn_broadcast_ip(void){last=0;calls++;return 1;}
bool a_ldn_party(int *n, int *max, char *id, size_t size){last=0;calls++;return 1;}
void a_ldn_send(const VPacket *p, const void *data, uint32_t len){last=0;calls++;}
void a_ldn_send_aux(const void *data, uint32_t len){last=0;calls++;}
void a_ldn_hub_check(const char *server, const char *key){last=0;calls++;}
int a_ldn_hub_status(const char *server,const char *key,int *ms,int *hubs){last=0;calls++;return 1;}
void a_vsock_deliver(const VPacket *p,const void *data,uint32_t len){last=0;calls++;}
void a_vsock_peer_gone(uint32_t ip){last=0;calls++;}
void a_vsock_network_down(void){last=0;calls++;}
void a_ldn_browse_refresh(const char *server,const char *key){last=0;calls++;}
int a_ldn_browse_state(void){last=0;calls++;return 1;}
int a_ldn_browse_count(void){last=0;calls++;return 1;}
bool a_ldn_browse_entry(int i,LdnBrowseEntry *out){last=0;calls++;return 1;}
void a_ldn_yuzu_deliver(const VPacket *p,const void *data,uint32_t len){last=0;calls++;}
void a_ldn_yuzu_info(const uint8_t *info,uint32_t size){last=0;calls++;}
void a_ldn_yuzu_log_netinfo(const uint8_t *info,uint32_t size,const char *tag){last=0;calls++;}
void a_ldn_yuzu_add_node(const uint8_t *node,uint32_t size){last=0;calls++;}
void a_ldn_yuzu_remove_node(const uint8_t *node,uint32_t size){last=0;calls++;}
bool a_ldn_yuzu_local_ap(uint8_t *info,uint32_t size){last=0;calls++;return 1;}
void a_ldn_yuzu_down(void){last=0;calls++;}
void a_ldn_crash_dump_table(void){last=0;calls++;}
void a_vsock_dump_sockets(const char *tag){last=0;calls++;}
void r_ldn_initialize(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_finalize(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_get_state(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_get_reason(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_attach_event(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_get_network_info(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_get_ipv4(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_get_sec_param(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_get_net_config(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_open_ap(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_close_ap(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_create(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_create_private(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_destroy(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_set_advertise(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_set_accept(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_reject(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_open_station(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_close_station(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_scan(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_connect(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_connect2(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_connect_private(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_ldn_disconnect(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_initialize(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_finalize(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_errno(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_errno_c(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_set_errno_c(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_socket(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_socket_c(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_close(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_close_c(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_bind(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_bind_c(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_listen(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_accept(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_connect(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_connect_c(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_send(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_send_c(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_sendto(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_recv(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_recv_c(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_recvfrom(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_shutdown(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_poll(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_poll_c(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_fcntl(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_fcntl_c(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_setsockopt(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_setsockopt_c(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_getsockopt(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_getsockopt_c(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_getsockname(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_getsockname_c(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_getpeername(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_getpeername_c(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_getaddrinfo(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_freeaddrinfo(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_gethostbyname(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_gethostbyname_opt(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_cancel_handle(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
void r_sock_cancel(Cpu *c){last=1;calls++;c->r[0]=0x100+1;}
bool r_ldn_net_up(void){last=1;calls++;return 1;}
bool r_ldn_hosting(void){last=1;calls++;return 1;}
uint32_t r_ldn_own_ip(void){last=1;calls++;return 1;}
uint32_t r_ldn_broadcast_ip(void){last=1;calls++;return 1;}
bool r_ldn_party(int *n, int *max, char *id, size_t size){last=1;calls++;return 1;}
void r_ldn_send(const VPacket *p, const void *data, uint32_t len){last=1;calls++;}
void r_ldn_send_aux(const void *data, uint32_t len){last=1;calls++;}
void r_ldn_hub_check(const char *server, const char *key){last=1;calls++;}
int r_ldn_hub_status(const char *server,const char *key,int *ms,int *hubs){last=1;calls++;return 1;}
void r_vsock_deliver(const VPacket *p,const void *data,uint32_t len){last=1;calls++;}
void r_vsock_peer_gone(uint32_t ip){last=1;calls++;}
void r_vsock_network_down(void){last=1;calls++;}
bool r_ldn_crossplay(void){last=1;calls++;return 1;}
void r_ldn_send_voice(const void*,uint32_t){last=1;calls++;}
bool r_ldn_session_code(char *out,size_t size){last=1;calls++;if(size)out[0]=0;return false;}
bool r_ldn_join_code(const char *code,const char *server){last=1;calls++;return false;}
int r_ldn_invite_state(char *code,size_t size){last=1;calls++;if(size)code[0]=0;return 0;}
void n_ldn_initialize(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_finalize(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_get_state(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_get_reason(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_attach_event(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_get_network_info(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_get_ipv4(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_get_sec_param(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_get_net_config(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_open_ap(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_close_ap(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_create(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_create_private(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_destroy(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_set_advertise(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_set_accept(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_reject(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_open_station(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_close_station(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_scan(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_connect(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_connect2(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_connect_private(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_ldn_disconnect(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_initialize(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_finalize(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_errno(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_errno_c(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_set_errno_c(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_socket(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_socket_c(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_close(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_close_c(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_bind(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_bind_c(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_listen(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_accept(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_connect(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_connect_c(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_send(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_send_c(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_sendto(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_recv(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_recv_c(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_recvfrom(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_shutdown(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_poll(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_poll_c(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_fcntl(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_fcntl_c(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_setsockopt(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_setsockopt_c(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_getsockopt(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_getsockopt_c(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_getsockname(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_getsockname_c(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_getpeername(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_getpeername_c(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_getaddrinfo(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_freeaddrinfo(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_gethostbyname(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_gethostbyname_opt(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_cancel_handle(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
void n_sock_cancel(Cpu *c){last=2;calls++;c->r[0]=0x100+0;}
bool n_ldn_net_up(void){last=2;calls++;return 1;}
bool n_ldn_hosting(void){last=2;calls++;return 1;}
uint32_t n_ldn_own_ip(void){last=2;calls++;return 1;}
uint32_t n_ldn_broadcast_ip(void){last=2;calls++;return 1;}
bool n_ldn_party(int *n, int *max, char *id, size_t size){last=2;calls++;return 1;}
void n_ldn_send(const VPacket *p, const void *data, uint32_t len){last=2;calls++;}
void n_ldn_send_aux(const void *data, uint32_t len){last=2;calls++;}
void n_ldn_hub_check(const char *server, const char *key){last=2;calls++;}
int n_ldn_hub_status(const char *server,const char *key,int *ms,int *hubs){last=2;calls++;return 1;}
void n_vsock_deliver(const VPacket *p,const void *data,uint32_t len){last=2;calls++;}
void n_vsock_peer_gone(uint32_t ip){last=2;calls++;}
void n_vsock_network_down(void){last=2;calls++;}
int main(void){Cpu c={0};
g_config.network_backend=0;
last=-1;calls=0;net_dispatch_0(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_1(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_2(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_3(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_4(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_5(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_6(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_7(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_8(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_9(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_10(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_11(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_12(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_13(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_14(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_15(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_16(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_17(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_18(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_19(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_20(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_21(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_22(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_23(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_24(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_25(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_26(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_27(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_28(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_29(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_30(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_31(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_32(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_33(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_34(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_35(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_36(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_37(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_38(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_39(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_40(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_41(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_42(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_43(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_44(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_45(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_46(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_47(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_48(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_49(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_50(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_51(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_52(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_53(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_54(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_55(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_56(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_57(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_58(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_59(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_60(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_61(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_62(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_63(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;ldn_net_up();assert(last==0);last=-1;vsock_network_down();assert(last==0);
g_config.network_backend=1;
last=-1;calls=0;net_dispatch_0(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_1(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_2(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_3(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_4(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_5(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_6(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_7(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_8(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_9(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_10(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_11(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_12(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_13(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_14(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_15(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_16(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_17(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_18(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_19(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_20(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_21(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_22(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_23(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_24(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_25(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_26(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_27(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_28(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_29(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_30(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_31(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_32(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_33(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_34(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_35(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_36(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_37(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_38(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_39(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_40(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_41(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_42(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_43(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_44(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_45(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_46(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_47(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_48(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_49(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_50(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_51(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_52(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_53(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_54(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_55(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_56(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_57(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_58(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_59(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_60(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_61(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_62(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;calls=0;net_dispatch_63(&c);assert(last==1&&calls==1&&c.r[0]==0x100+1);
last=-1;ldn_net_up();assert(last==1);last=-1;vsock_network_down();assert(last==1);
g_config.network_backend=2;
last=-1;calls=0;net_dispatch_0(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_1(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_2(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_3(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_4(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_5(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_6(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_7(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_8(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_9(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_10(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_11(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_12(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_13(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_14(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_15(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_16(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_17(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_18(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_19(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_20(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_21(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_22(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_23(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_24(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_25(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_26(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_27(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_28(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_29(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_30(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_31(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_32(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_33(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_34(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_35(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_36(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_37(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_38(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_39(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_40(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_41(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_42(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_43(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_44(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_45(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_46(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_47(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_48(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_49(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_50(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_51(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_52(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_53(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_54(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_55(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_56(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_57(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_58(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_59(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_60(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_61(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_62(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;calls=0;net_dispatch_63(&c);assert(last==0&&calls==1&&c.r[0]==0x100+0);
last=-1;ldn_net_up();assert(last==0);last=-1;vsock_network_down();assert(last==0);
g_config.network_backend=1;calls=0;ldn_yuzu_down();assert(calls==0);g_config.network_backend=2;calls=0;ldn_yuzu_down();assert(calls==1);
puts("PASS: actual production dispatcher: 64 imports x 2 backends and removed-native fallback, status/socket routing, inactive yuzu callbacks blocked");return 0;}
