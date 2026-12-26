#include "../hle.h"
#include "../config.h"
#include "net.h"
#include "yuzu_room.h"
void a_ldn_initialize(Cpu *c);
void a_ldn_finalize(Cpu *c);
void a_ldn_get_state(Cpu *c);
void a_ldn_get_reason(Cpu *c);
void a_ldn_attach_event(Cpu *c);
void a_ldn_get_network_info(Cpu *c);
void a_ldn_get_ipv4(Cpu *c);
void a_ldn_get_sec_param(Cpu *c);
void a_ldn_get_net_config(Cpu *c);
void a_ldn_open_ap(Cpu *c);
void a_ldn_close_ap(Cpu *c);
void a_ldn_create(Cpu *c);
void a_ldn_create_private(Cpu *c);
void a_ldn_destroy(Cpu *c);
void a_ldn_set_advertise(Cpu *c);
void a_ldn_set_accept(Cpu *c);
void a_ldn_reject(Cpu *c);
void a_ldn_open_station(Cpu *c);
void a_ldn_close_station(Cpu *c);
void a_ldn_scan(Cpu *c);
void a_ldn_connect(Cpu *c);
void a_ldn_connect2(Cpu *c);
void a_ldn_connect_private(Cpu *c);
void a_ldn_disconnect(Cpu *c);
void a_sock_initialize(Cpu *c);
void a_sock_finalize(Cpu *c);
void a_sock_errno(Cpu *c);
void a_sock_errno_c(Cpu *c);
void a_sock_set_errno_c(Cpu *c);
void a_sock_socket(Cpu *c);
void a_sock_socket_c(Cpu *c);
void a_sock_close(Cpu *c);
void a_sock_close_c(Cpu *c);
void a_sock_bind(Cpu *c);
void a_sock_bind_c(Cpu *c);
void a_sock_listen(Cpu *c);
void a_sock_accept(Cpu *c);
void a_sock_connect(Cpu *c);
void a_sock_connect_c(Cpu *c);
void a_sock_send(Cpu *c);
void a_sock_send_c(Cpu *c);
void a_sock_sendto(Cpu *c);
void a_sock_recv(Cpu *c);
void a_sock_recv_c(Cpu *c);
void a_sock_recvfrom(Cpu *c);
void a_sock_shutdown(Cpu *c);
void a_sock_poll(Cpu *c);
void a_sock_poll_c(Cpu *c);
void a_sock_fcntl(Cpu *c);
void a_sock_fcntl_c(Cpu *c);
void a_sock_setsockopt(Cpu *c);
void a_sock_setsockopt_c(Cpu *c);
void a_sock_getsockopt(Cpu *c);
void a_sock_getsockopt_c(Cpu *c);
void a_sock_getsockname(Cpu *c);
void a_sock_getsockname_c(Cpu *c);
void a_sock_getpeername(Cpu *c);
void a_sock_getpeername_c(Cpu *c);
void a_sock_getaddrinfo(Cpu *c);
void a_sock_freeaddrinfo(Cpu *c);
void a_sock_gethostbyname(Cpu *c);
void a_sock_gethostbyname_opt(Cpu *c);
void a_sock_cancel_handle(Cpu *c);
void a_sock_cancel(Cpu *c);
void r_ldn_initialize(Cpu *c);
void r_ldn_finalize(Cpu *c);
void r_ldn_get_state(Cpu *c);
void r_ldn_get_reason(Cpu *c);
void r_ldn_attach_event(Cpu *c);
void r_ldn_get_network_info(Cpu *c);
void r_ldn_get_ipv4(Cpu *c);
void r_ldn_get_sec_param(Cpu *c);
void r_ldn_get_net_config(Cpu *c);
void r_ldn_open_ap(Cpu *c);
void r_ldn_close_ap(Cpu *c);
void r_ldn_create(Cpu *c);
void r_ldn_create_private(Cpu *c);
void r_ldn_destroy(Cpu *c);
void r_ldn_set_advertise(Cpu *c);
void r_ldn_set_accept(Cpu *c);
void r_ldn_reject(Cpu *c);
void r_ldn_open_station(Cpu *c);
void r_ldn_close_station(Cpu *c);
void r_ldn_scan(Cpu *c);
void r_ldn_connect(Cpu *c);
void r_ldn_connect2(Cpu *c);
void r_ldn_connect_private(Cpu *c);
void r_ldn_disconnect(Cpu *c);
void r_sock_initialize(Cpu *c);
void r_sock_finalize(Cpu *c);
void r_sock_errno(Cpu *c);
void r_sock_errno_c(Cpu *c);
void r_sock_set_errno_c(Cpu *c);
void r_sock_socket(Cpu *c);
void r_sock_socket_c(Cpu *c);
void r_sock_close(Cpu *c);
void r_sock_close_c(Cpu *c);
void r_sock_bind(Cpu *c);
void r_sock_bind_c(Cpu *c);
void r_sock_listen(Cpu *c);
void r_sock_accept(Cpu *c);
void r_sock_connect(Cpu *c);
void r_sock_connect_c(Cpu *c);
void r_sock_send(Cpu *c);
void r_sock_send_c(Cpu *c);
void r_sock_sendto(Cpu *c);
void r_sock_recv(Cpu *c);
void r_sock_recv_c(Cpu *c);
void r_sock_recvfrom(Cpu *c);
void r_sock_shutdown(Cpu *c);
void r_sock_poll(Cpu *c);
void r_sock_poll_c(Cpu *c);
void r_sock_fcntl(Cpu *c);
void r_sock_fcntl_c(Cpu *c);
void r_sock_setsockopt(Cpu *c);
void r_sock_setsockopt_c(Cpu *c);
void r_sock_getsockopt(Cpu *c);
void r_sock_getsockopt_c(Cpu *c);
void r_sock_getsockname(Cpu *c);
void r_sock_getsockname_c(Cpu *c);
void r_sock_getpeername(Cpu *c);
void r_sock_getpeername_c(Cpu *c);
void r_sock_getaddrinfo(Cpu *c);
void r_sock_freeaddrinfo(Cpu *c);
void r_sock_gethostbyname(Cpu *c);
void r_sock_gethostbyname_opt(Cpu *c);
void r_sock_cancel_handle(Cpu *c);
void r_sock_cancel(Cpu *c);
void n_ldn_initialize(Cpu *c);
void n_ldn_finalize(Cpu *c);
void n_ldn_get_state(Cpu *c);
void n_ldn_get_reason(Cpu *c);
void n_ldn_attach_event(Cpu *c);
void n_ldn_get_network_info(Cpu *c);
void n_ldn_get_ipv4(Cpu *c);
void n_ldn_get_sec_param(Cpu *c);
void n_ldn_get_net_config(Cpu *c);
void n_ldn_open_ap(Cpu *c);
void n_ldn_close_ap(Cpu *c);
void n_ldn_create(Cpu *c);
void n_ldn_create_private(Cpu *c);
void n_ldn_destroy(Cpu *c);
void n_ldn_set_advertise(Cpu *c);
void n_ldn_set_accept(Cpu *c);
void n_ldn_reject(Cpu *c);
void n_ldn_open_station(Cpu *c);
void n_ldn_close_station(Cpu *c);
void n_ldn_scan(Cpu *c);
void n_ldn_connect(Cpu *c);
void n_ldn_connect2(Cpu *c);
void n_ldn_connect_private(Cpu *c);
void n_ldn_disconnect(Cpu *c);
void n_sock_initialize(Cpu *c);
void n_sock_finalize(Cpu *c);
void n_sock_errno(Cpu *c);
void n_sock_errno_c(Cpu *c);
void n_sock_set_errno_c(Cpu *c);
void n_sock_socket(Cpu *c);
void n_sock_socket_c(Cpu *c);
void n_sock_close(Cpu *c);
void n_sock_close_c(Cpu *c);
void n_sock_bind(Cpu *c);
void n_sock_bind_c(Cpu *c);
void n_sock_listen(Cpu *c);
void n_sock_accept(Cpu *c);
void n_sock_connect(Cpu *c);
void n_sock_connect_c(Cpu *c);
void n_sock_send(Cpu *c);
void n_sock_send_c(Cpu *c);
void n_sock_sendto(Cpu *c);
void n_sock_recv(Cpu *c);
void n_sock_recv_c(Cpu *c);
void n_sock_recvfrom(Cpu *c);
void n_sock_shutdown(Cpu *c);
void n_sock_poll(Cpu *c);
void n_sock_poll_c(Cpu *c);
void n_sock_fcntl(Cpu *c);
void n_sock_fcntl_c(Cpu *c);
void n_sock_setsockopt(Cpu *c);
void n_sock_setsockopt_c(Cpu *c);
void n_sock_getsockopt(Cpu *c);
void n_sock_getsockopt_c(Cpu *c);
void n_sock_getsockname(Cpu *c);
void n_sock_getsockname_c(Cpu *c);
void n_sock_getpeername(Cpu *c);
void n_sock_getpeername_c(Cpu *c);
void n_sock_getaddrinfo(Cpu *c);
void n_sock_freeaddrinfo(Cpu *c);
void n_sock_gethostbyname(Cpu *c);
void n_sock_gethostbyname_opt(Cpu *c);
void n_sock_cancel_handle(Cpu *c);
void n_sock_cancel(Cpu *c);

int network_backend(void) { return g_config.network_backend == 1 ? 1 : 0; }
HLE_FUNC("_ZN2nn3ldn10InitializeEv", net_dispatch_0) {
 switch(network_backend()) {
 case 0: a_ldn_initialize(c); return;
 case 1: r_ldn_initialize(c); return;
 case 2: n_ldn_initialize(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn8FinalizeEv", net_dispatch_1) {
 switch(network_backend()) {
 case 0: a_ldn_finalize(c); return;
 case 1: r_ldn_finalize(c); return;
 case 2: n_ldn_finalize(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn8GetStateEv", net_dispatch_2) {
 switch(network_backend()) {
 case 0: a_ldn_get_state(c); return;
 case 1: r_ldn_get_state(c); return;
 case 2: n_ldn_get_state(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn19GetDisconnectReasonEv", net_dispatch_3) {
 switch(network_backend()) {
 case 0: a_ldn_get_reason(c); return;
 case 1: r_ldn_get_reason(c); return;
 case 2: n_ldn_get_reason(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn22AttachStateChangeEventEPNS_2os15SystemEventTypeE", net_dispatch_4) {
 switch(network_backend()) {
 case 0: a_ldn_attach_event(c); return;
 case 1: r_ldn_attach_event(c); return;
 case 2: n_ldn_attach_event(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn14GetNetworkInfoEPNS0_11NetworkInfoE", net_dispatch_5) {
 switch(network_backend()) {
 case 0: a_ldn_get_network_info(c); return;
 case 1: r_ldn_get_network_info(c); return;
 case 2: n_ldn_get_network_info(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn14GetIpv4AddressEPNS0_11Ipv4AddressEPNS0_10SubnetMaskE", net_dispatch_6) {
 switch(network_backend()) {
 case 0: a_ldn_get_ipv4(c); return;
 case 1: r_ldn_get_ipv4(c); return;
 case 2: n_ldn_get_ipv4(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn20GetSecurityParameterEPNS0_17SecurityParameterE", net_dispatch_7) {
 switch(network_backend()) {
 case 0: a_ldn_get_sec_param(c); return;
 case 1: r_ldn_get_sec_param(c); return;
 case 2: n_ldn_get_sec_param(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn16GetNetworkConfigEPNS0_13NetworkConfigE", net_dispatch_8) {
 switch(network_backend()) {
 case 0: a_ldn_get_net_config(c); return;
 case 1: r_ldn_get_net_config(c); return;
 case 2: n_ldn_get_net_config(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn15OpenAccessPointEv", net_dispatch_9) {
 switch(network_backend()) {
 case 0: a_ldn_open_ap(c); return;
 case 1: r_ldn_open_ap(c); return;
 case 2: n_ldn_open_ap(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn16CloseAccessPointEv", net_dispatch_10) {
 switch(network_backend()) {
 case 0: a_ldn_close_ap(c); return;
 case 1: r_ldn_close_ap(c); return;
 case 2: n_ldn_close_ap(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn13CreateNetworkERKNS0_13NetworkConfigERKNS0_14SecurityConfigERKNS0_10UserConfigE", net_dispatch_11) {
 switch(network_backend()) {
 case 0: a_ldn_create(c); return;
 case 1: r_ldn_create(c); return;
 case 2: n_ldn_create(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn20CreateNetworkPrivateERKNS0_13NetworkConfigERKNS0_14SecurityConfigERKNS0_17SecurityParameterERKNS0_10UserConfigEiPKNS0_12AddressEntryE", net_dispatch_12) {
 switch(network_backend()) {
 case 0: a_ldn_create_private(c); return;
 case 1: r_ldn_create_private(c); return;
 case 2: n_ldn_create_private(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn14DestroyNetworkEv", net_dispatch_13) {
 switch(network_backend()) {
 case 0: a_ldn_destroy(c); return;
 case 1: r_ldn_destroy(c); return;
 case 2: n_ldn_destroy(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn16SetAdvertiseDataEPKvj", net_dispatch_14) {
 switch(network_backend()) {
 case 0: a_ldn_set_advertise(c); return;
 case 1: r_ldn_set_advertise(c); return;
 case 2: n_ldn_set_advertise(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn22SetStationAcceptPolicyENS0_12AcceptPolicyE", net_dispatch_15) {
 switch(network_backend()) {
 case 0: a_ldn_set_accept(c); return;
 case 1: r_ldn_set_accept(c); return;
 case 2: n_ldn_set_accept(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn6RejectENS0_11Ipv4AddressE", net_dispatch_16) {
 switch(network_backend()) {
 case 0: a_ldn_reject(c); return;
 case 1: r_ldn_reject(c); return;
 case 2: n_ldn_reject(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn11OpenStationEv", net_dispatch_17) {
 switch(network_backend()) {
 case 0: a_ldn_open_station(c); return;
 case 1: r_ldn_open_station(c); return;
 case 2: n_ldn_open_station(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn12CloseStationEv", net_dispatch_18) {
 switch(network_backend()) {
 case 0: a_ldn_close_station(c); return;
 case 1: r_ldn_close_station(c); return;
 case 2: n_ldn_close_station(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn4ScanEPNS0_11NetworkInfoEPiiRKNS0_10ScanFilterEi", net_dispatch_19) {
 switch(network_backend()) {
 case 0: a_ldn_scan(c); return;
 case 1: r_ldn_scan(c); return;
 case 2: n_ldn_scan(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn7ConnectERKNS0_11NetworkInfoERKNS0_14SecurityConfigERKNS0_10UserConfigEiNS0_13ConnectOptionE", net_dispatch_20) {
 switch(network_backend()) {
 case 0: a_ldn_connect(c); return;
 case 1: r_ldn_connect(c); return;
 case 2: n_ldn_connect(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn7ConnectERKNS0_11NetworkInfoERKNS0_14SecurityConfigERKNS0_10UserConfigEi", net_dispatch_21) {
 switch(network_backend()) {
 case 0: a_ldn_connect2(c); return;
 case 1: r_ldn_connect2(c); return;
 case 2: n_ldn_connect2(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn14ConnectPrivateERKNS0_13NetworkConfigERKNS0_14SecurityConfigERKNS0_17SecurityParameterERKNS0_10UserConfigEiNS0_13ConnectOptionE", net_dispatch_22) {
 switch(network_backend()) {
 case 0: a_ldn_connect_private(c); return;
 case 1: r_ldn_connect_private(c); return;
 case 2: n_ldn_connect_private(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn3ldn10DisconnectEv", net_dispatch_23) {
 switch(network_backend()) {
 case 0: a_ldn_disconnect(c); return;
 case 1: r_ldn_disconnect(c); return;
 case 2: n_ldn_disconnect(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket10InitializeEPvjji", net_dispatch_24) {
 switch(network_backend()) {
 case 0: a_sock_initialize(c); return;
 case 1: r_sock_initialize(c); return;
 case 2: n_sock_initialize(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket8FinalizeEv", net_dispatch_25) {
 switch(network_backend()) {
 case 0: a_sock_finalize(c); return;
 case 1: r_sock_finalize(c); return;
 case 2: n_sock_finalize(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket12GetLastErrnoEv", net_dispatch_26) {
 switch(network_backend()) {
 case 0: a_sock_errno(c); return;
 case 1: r_sock_errno(c); return;
 case 2: n_sock_errno(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("nnsocketGetLastErrno", net_dispatch_27) {
 switch(network_backend()) {
 case 0: a_sock_errno_c(c); return;
 case 1: r_sock_errno_c(c); return;
 case 2: n_sock_errno_c(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("nnsocketSetLastErrno", net_dispatch_28) {
 switch(network_backend()) {
 case 0: a_sock_set_errno_c(c); return;
 case 1: r_sock_set_errno_c(c); return;
 case 2: n_sock_set_errno_c(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket6SocketEiii", net_dispatch_29) {
 switch(network_backend()) {
 case 0: a_sock_socket(c); return;
 case 1: r_sock_socket(c); return;
 case 2: n_sock_socket(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("nnsocketSocket", net_dispatch_30) {
 switch(network_backend()) {
 case 0: a_sock_socket_c(c); return;
 case 1: r_sock_socket_c(c); return;
 case 2: n_sock_socket_c(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket5CloseEi", net_dispatch_31) {
 switch(network_backend()) {
 case 0: a_sock_close(c); return;
 case 1: r_sock_close(c); return;
 case 2: n_sock_close(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("nnsocketClose", net_dispatch_32) {
 switch(network_backend()) {
 case 0: a_sock_close_c(c); return;
 case 1: r_sock_close_c(c); return;
 case 2: n_sock_close_c(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket4BindEiPK8sockaddrj", net_dispatch_33) {
 switch(network_backend()) {
 case 0: a_sock_bind(c); return;
 case 1: r_sock_bind(c); return;
 case 2: n_sock_bind(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("nnsocketBind", net_dispatch_34) {
 switch(network_backend()) {
 case 0: a_sock_bind_c(c); return;
 case 1: r_sock_bind_c(c); return;
 case 2: n_sock_bind_c(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket6ListenEii", net_dispatch_35) {
 switch(network_backend()) {
 case 0: a_sock_listen(c); return;
 case 1: r_sock_listen(c); return;
 case 2: n_sock_listen(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket6AcceptEiP8sockaddrPj", net_dispatch_36) {
 switch(network_backend()) {
 case 0: a_sock_accept(c); return;
 case 1: r_sock_accept(c); return;
 case 2: n_sock_accept(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket7ConnectEiPK8sockaddrj", net_dispatch_37) {
 switch(network_backend()) {
 case 0: a_sock_connect(c); return;
 case 1: r_sock_connect(c); return;
 case 2: n_sock_connect(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("nnsocketConnect", net_dispatch_38) {
 switch(network_backend()) {
 case 0: a_sock_connect_c(c); return;
 case 1: r_sock_connect_c(c); return;
 case 2: n_sock_connect_c(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket4SendEiPKvji", net_dispatch_39) {
 switch(network_backend()) {
 case 0: a_sock_send(c); return;
 case 1: r_sock_send(c); return;
 case 2: n_sock_send(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("nnsocketSend", net_dispatch_40) {
 switch(network_backend()) {
 case 0: a_sock_send_c(c); return;
 case 1: r_sock_send_c(c); return;
 case 2: n_sock_send_c(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket6SendToEiPKvjiPK8sockaddrj", net_dispatch_41) {
 switch(network_backend()) {
 case 0: a_sock_sendto(c); return;
 case 1: r_sock_sendto(c); return;
 case 2: n_sock_sendto(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket4RecvEiPvji", net_dispatch_42) {
 switch(network_backend()) {
 case 0: a_sock_recv(c); return;
 case 1: r_sock_recv(c); return;
 case 2: n_sock_recv(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("nnsocketRecv", net_dispatch_43) {
 switch(network_backend()) {
 case 0: a_sock_recv_c(c); return;
 case 1: r_sock_recv_c(c); return;
 case 2: n_sock_recv_c(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket8RecvFromEiPvjiP8sockaddrPj", net_dispatch_44) {
 switch(network_backend()) {
 case 0: a_sock_recvfrom(c); return;
 case 1: r_sock_recvfrom(c); return;
 case 2: n_sock_recvfrom(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket8ShutdownEii", net_dispatch_45) {
 switch(network_backend()) {
 case 0: a_sock_shutdown(c); return;
 case 1: r_sock_shutdown(c); return;
 case 2: n_sock_shutdown(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket4PollEP6pollfdmi", net_dispatch_46) {
 switch(network_backend()) {
 case 0: a_sock_poll(c); return;
 case 1: r_sock_poll(c); return;
 case 2: n_sock_poll(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("nnsocketPoll", net_dispatch_47) {
 switch(network_backend()) {
 case 0: a_sock_poll_c(c); return;
 case 1: r_sock_poll_c(c); return;
 case 2: n_sock_poll_c(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket5FcntlEiiz", net_dispatch_48) {
 switch(network_backend()) {
 case 0: a_sock_fcntl(c); return;
 case 1: r_sock_fcntl(c); return;
 case 2: n_sock_fcntl(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("nnsocketFcntl", net_dispatch_49) {
 switch(network_backend()) {
 case 0: a_sock_fcntl_c(c); return;
 case 1: r_sock_fcntl_c(c); return;
 case 2: n_sock_fcntl_c(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket10SetSockOptEiiiPKvj", net_dispatch_50) {
 switch(network_backend()) {
 case 0: a_sock_setsockopt(c); return;
 case 1: r_sock_setsockopt(c); return;
 case 2: n_sock_setsockopt(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("nnsocketSetSockOpt", net_dispatch_51) {
 switch(network_backend()) {
 case 0: a_sock_setsockopt_c(c); return;
 case 1: r_sock_setsockopt_c(c); return;
 case 2: n_sock_setsockopt_c(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket10GetSockOptEiiiPvPj", net_dispatch_52) {
 switch(network_backend()) {
 case 0: a_sock_getsockopt(c); return;
 case 1: r_sock_getsockopt(c); return;
 case 2: n_sock_getsockopt(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("nnsocketGetSockOpt", net_dispatch_53) {
 switch(network_backend()) {
 case 0: a_sock_getsockopt_c(c); return;
 case 1: r_sock_getsockopt_c(c); return;
 case 2: n_sock_getsockopt_c(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket11GetSockNameEiP8sockaddrPj", net_dispatch_54) {
 switch(network_backend()) {
 case 0: a_sock_getsockname(c); return;
 case 1: r_sock_getsockname(c); return;
 case 2: n_sock_getsockname(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("nnsocketGetSockName", net_dispatch_55) {
 switch(network_backend()) {
 case 0: a_sock_getsockname_c(c); return;
 case 1: r_sock_getsockname_c(c); return;
 case 2: n_sock_getsockname_c(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket11GetPeerNameEiP8sockaddrPj", net_dispatch_56) {
 switch(network_backend()) {
 case 0: a_sock_getpeername(c); return;
 case 1: r_sock_getpeername(c); return;
 case 2: n_sock_getpeername(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("nnsocketGetPeerName", net_dispatch_57) {
 switch(network_backend()) {
 case 0: a_sock_getpeername_c(c); return;
 case 1: r_sock_getpeername_c(c); return;
 case 2: n_sock_getpeername_c(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket11GetAddrInfoEPKcS2_PK8addrinfoPPS3_", net_dispatch_58) {
 switch(network_backend()) {
 case 0: a_sock_getaddrinfo(c); return;
 case 1: r_sock_getaddrinfo(c); return;
 case 2: n_sock_getaddrinfo(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket12FreeAddrInfoEP8addrinfo", net_dispatch_59) {
 switch(network_backend()) {
 case 0: a_sock_freeaddrinfo(c); return;
 case 1: r_sock_freeaddrinfo(c); return;
 case 2: n_sock_freeaddrinfo(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("_ZN2nn6socket13GetHostByNameEPKc", net_dispatch_60) {
 switch(network_backend()) {
 case 0: a_sock_gethostbyname(c); return;
 case 1: r_sock_gethostbyname(c); return;
 case 2: n_sock_gethostbyname(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("nnsocketGetHostByNameWithOptions", net_dispatch_61) {
 switch(network_backend()) {
 case 0: a_sock_gethostbyname_opt(c); return;
 case 1: r_sock_gethostbyname_opt(c); return;
 case 2: n_sock_gethostbyname_opt(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("nnsocketRequestCancelHandle", net_dispatch_62) {
 switch(network_backend()) {
 case 0: a_sock_cancel_handle(c); return;
 case 1: r_sock_cancel_handle(c); return;
 case 2: n_sock_cancel_handle(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
HLE_FUNC("nnsocketCancel", net_dispatch_63) {
 switch(network_backend()) {
 case 0: a_sock_cancel(c); return;
 case 1: r_sock_cancel(c); return;
 case 2: n_sock_cancel(c); return;
 default: RET(MAKE_RESULT(203,32)); return;
 }
}
bool a_ldn_net_up(void);
bool r_ldn_net_up(void);
bool n_ldn_net_up(void);
bool ldn_net_up(void) { switch(network_backend()) {
case 0: return a_ldn_net_up();
case 1: return r_ldn_net_up();
case 2: return n_ldn_net_up();
default: return 0; } }
bool a_ldn_hosting(void);
bool r_ldn_hosting(void);
bool n_ldn_hosting(void);
bool ldn_hosting(void) { switch(network_backend()) {
case 0: return a_ldn_hosting();
case 1: return r_ldn_hosting();
case 2: return n_ldn_hosting();
default: return 0; } }
uint32_t a_ldn_own_ip(void);
uint32_t r_ldn_own_ip(void);
uint32_t n_ldn_own_ip(void);
uint32_t ldn_own_ip(void) { switch(network_backend()) {
case 0: return a_ldn_own_ip();
case 1: return r_ldn_own_ip();
case 2: return n_ldn_own_ip();
default: return 0; } }
uint32_t a_ldn_broadcast_ip(void);
uint32_t r_ldn_broadcast_ip(void);
uint32_t n_ldn_broadcast_ip(void);
uint32_t ldn_broadcast_ip(void) { switch(network_backend()) {
case 0: return a_ldn_broadcast_ip();
case 1: return r_ldn_broadcast_ip();
case 2: return n_ldn_broadcast_ip();
default: return 0; } }
bool a_ldn_party(int *n, int *max, char *id, size_t size);
bool r_ldn_party(int *n, int *max, char *id, size_t size);
bool n_ldn_party(int *n, int *max, char *id, size_t size);
bool ldn_party(int *n, int *max, char *id, size_t size) { switch(network_backend()) {
case 0: return a_ldn_party(n,max,id,size);
case 1: return r_ldn_party(n,max,id,size);
case 2: return n_ldn_party(n,max,id,size);
default: return 0; } }
void a_ldn_send(const VPacket *p, const void *data, uint32_t len);
void r_ldn_send(const VPacket *p, const void *data, uint32_t len);
void n_ldn_send(const VPacket *p, const void *data, uint32_t len);
void ldn_send(const VPacket *p, const void *data, uint32_t len) { switch(network_backend()) {
case 0: a_ldn_send(p,data,len); return;
case 1: r_ldn_send(p,data,len); return;
case 2: n_ldn_send(p,data,len); return;
default: return; } }
void a_ldn_send_aux(const void *data, uint32_t len);
void r_ldn_send_aux(const void *data, uint32_t len);
void n_ldn_send_aux(const void *data, uint32_t len);
void ldn_send_aux(const void *data, uint32_t len) { switch(network_backend()) {
case 0: a_ldn_send_aux(data,len); return;
case 1: r_ldn_send_aux(data,len); return;
case 2: n_ldn_send_aux(data,len); return;
default: return; } }
void a_ldn_hub_check(const char *server, const char *key);
void r_ldn_hub_check(const char *server, const char *key);
void n_ldn_hub_check(const char *server, const char *key);
void ldn_hub_check(const char *server, const char *key) { switch(network_backend()) {
case 0: a_ldn_hub_check(server,key); return;
case 1: r_ldn_hub_check(server,key); return;
case 2: n_ldn_hub_check(server,key); return;
default: return; } }
int a_ldn_hub_status(const char *server,const char *key,int *ms,int *hubs);
int r_ldn_hub_status(const char *server,const char *key,int *ms,int *hubs);
int n_ldn_hub_status(const char *server,const char *key,int *ms,int *hubs);
int ldn_hub_status(const char *server,const char *key,int *ms,int *hubs) { switch(network_backend()) {
case 0: return a_ldn_hub_status(server,key,ms,hubs);
case 1: return r_ldn_hub_status(server,key,ms,hubs);
case 2: return n_ldn_hub_status(server,key,ms,hubs);
default: return 0; } }
void a_vsock_deliver(const VPacket *p,const void *data,uint32_t len);
void r_vsock_deliver(const VPacket *p,const void *data,uint32_t len);
void n_vsock_deliver(const VPacket *p,const void *data,uint32_t len);
void vsock_deliver(const VPacket *p,const void *data,uint32_t len) { switch(network_backend()) {
case 0: a_vsock_deliver(p,data,len); return;
case 1: r_vsock_deliver(p,data,len); return;
case 2: n_vsock_deliver(p,data,len); return;
default: return; } }
void a_vsock_peer_gone(uint32_t ip);
void r_vsock_peer_gone(uint32_t ip);
void n_vsock_peer_gone(uint32_t ip);
void vsock_peer_gone(uint32_t ip) { switch(network_backend()) {
case 0: a_vsock_peer_gone(ip); return;
case 1: r_vsock_peer_gone(ip); return;
case 2: n_vsock_peer_gone(ip); return;
default: return; } }
void a_vsock_network_down(void);
void r_vsock_network_down(void);
void n_vsock_network_down(void);
void vsock_network_down(void) { switch(network_backend()) {
case 0: a_vsock_network_down(); return;
case 1: r_vsock_network_down(); return;
case 2: n_vsock_network_down(); return;
default: return; } }
void a_ldn_browse_refresh(const char *server,const char *key);
void ldn_browse_refresh(const char *server,const char *key) { if(network_backend()==0) a_ldn_browse_refresh(server,key); }
int a_ldn_browse_state(void);
int ldn_browse_state(void) { if(network_backend()==0) return a_ldn_browse_state(); return HUB_OFF; }
int a_ldn_browse_count(void);
int ldn_browse_count(void) { if(network_backend()==0) return a_ldn_browse_count(); return 0; }
bool a_ldn_browse_entry(int i,LdnBrowseEntry *out);
bool ldn_browse_entry(int i,LdnBrowseEntry *out) { if(network_backend()==0) return a_ldn_browse_entry(i,out); return false; }
bool r_ldn_session_code(char *, size_t);
bool r_ldn_join_code(const char *, const char *);
int r_ldn_invite_state(char *, size_t);
bool ldn_session_code(char *out, size_t size) {
    return network_backend() == 1 && r_ldn_session_code(out, size);
}
bool ldn_join_code(const char *code, const char *server) {
    return network_backend() == 1 && r_ldn_join_code(code, server);
}
int ldn_invite_state(char *out, size_t size) {
    return network_backend() == 1 ? r_ldn_invite_state(out, size) : LDN_INVITE_NONE;
}
void a_ldn_yuzu_deliver(const VPacket *p,const void *data,uint32_t len);
void ldn_yuzu_deliver(const VPacket *p,const void *data,uint32_t len) { if(network_backend()==0) a_ldn_yuzu_deliver(p,data,len); }
void a_ldn_yuzu_info(const uint8_t *info,uint32_t size);
void ldn_yuzu_info(const uint8_t *info,uint32_t size) { if(network_backend()==0) a_ldn_yuzu_info(info,size); }
void a_ldn_yuzu_log_netinfo(const uint8_t *info,uint32_t size,const char *tag);
void ldn_yuzu_log_netinfo(const uint8_t *info,uint32_t size,const char *tag) { if(network_backend()==0) a_ldn_yuzu_log_netinfo(info,size,tag); }
void a_ldn_yuzu_add_node(const uint8_t *node,uint32_t size);
void ldn_yuzu_add_node(const uint8_t *node,uint32_t size) { if(network_backend()==0) a_ldn_yuzu_add_node(node,size); }
void a_ldn_yuzu_remove_node(const uint8_t *node,uint32_t size);
void ldn_yuzu_remove_node(const uint8_t *node,uint32_t size) { if(network_backend()==0) a_ldn_yuzu_remove_node(node,size); }
bool a_ldn_yuzu_local_ap(uint8_t *info,uint32_t size);
bool ldn_yuzu_local_ap(uint8_t *info,uint32_t size) { if(network_backend()==0) return a_ldn_yuzu_local_ap(info,size); return false; }
void a_ldn_yuzu_down(void);
void ldn_yuzu_down(void) { if(network_backend()==0) a_ldn_yuzu_down(); }
void a_ldn_crash_dump_table(void);
void ldn_crash_dump_table(void) { if(network_backend()==0) a_ldn_crash_dump_table(); }
void a_vsock_dump_sockets(const char *tag);
void vsock_dump_sockets(const char *tag) { if(network_backend()==0) a_vsock_dump_sockets(tag); }
bool r_ldn_crossplay(void);
bool ldn_crossplay(void) { return network_backend()==1 ? r_ldn_crossplay() : network_backend()==0 && yuzu_active(); }

bool a_ldn_offline(void);
bool r_ldn_offline(void);
bool ldn_offline(void) { return network_backend()==1 ? r_ldn_offline() && !recomp_multiplayer_active() : a_ldn_offline() && !yuzu_active(); }

uint32_t a_ldn_trial_peer(void);uint32_t r_ldn_trial_peer(void);uint32_t n_ldn_trial_peer(void);
uint32_t ldn_trial_peer(void) { switch(network_backend()) {
case 0:return a_ldn_trial_peer();case 1:return r_ldn_trial_peer();case 2:return n_ldn_trial_peer();default:return 0;
} }

bool r_ldn_has_peer(uint32_t ip);
bool ldn_join_has_peer(uint32_t ip){return network_backend()==0?a_ldn_has_peer(ip):network_backend()==1?r_ldn_has_peer(ip):false;}

uint32_t r_ldn_invite_take(void);
bool r_ldn_invite_current(uint32_t);
void r_ldn_scan_invite_only(bool);
int r_ldn_scan_rows(void);
uint32_t ldn_invite_take(void) { return network_backend()==1 ? r_ldn_invite_take() : 0; }
bool ldn_invite_current(uint32_t g) { return network_backend()==1 && r_ldn_invite_current(g); }
void ldn_scan_invite_only(bool on) { r_ldn_scan_invite_only(on); }
int ldn_scan_rows(void) { return network_backend()==1 ? r_ldn_scan_rows() : 0; }

bool r_ldn_autokick(int,int,const char*);
void r_ldn_autokick_tick(int);
bool ldn_autokick(int s,int w,const char*n) { return network_backend()==1 && r_ldn_autokick(s,w,n); }
void ldn_autokick_tick(int s) { if(network_backend()==1) r_ldn_autokick_tick(s); }
