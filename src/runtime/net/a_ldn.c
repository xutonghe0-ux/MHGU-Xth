// Isolated backend; guest imports are registered only by backend_dispatch.c.
#define ldn_broadcast_ip a_ldn_broadcast_ip
#define ldn_browse_count a_ldn_browse_count
#define ldn_browse_entry a_ldn_browse_entry
#define ldn_browse_refresh a_ldn_browse_refresh
#define ldn_browse_state a_ldn_browse_state
#define ldn_crash_dump_table a_ldn_crash_dump_table
#define ldn_crossplay a_ldn_crossplay
#define ldn_hosting a_ldn_hosting
#define ldn_hub_check a_ldn_hub_check
#define ldn_hub_status a_ldn_hub_status
#define ldn_log_state a_ldn_log_state
#define ldn_net_up a_ldn_net_up
#define ldn_own_ip a_ldn_own_ip
#define ldn_party a_ldn_party
#define ldn_send a_ldn_send
#define ldn_send_aux a_ldn_send_aux
#define ldn_yuzu_add_node a_ldn_yuzu_add_node
#define ldn_yuzu_deliver a_ldn_yuzu_deliver
#define ldn_yuzu_down a_ldn_yuzu_down
#define ldn_yuzu_info a_ldn_yuzu_info
#define ldn_yuzu_local_ap a_ldn_yuzu_local_ap
#define ldn_yuzu_log_netinfo a_ldn_yuzu_log_netinfo
#define ldn_yuzu_remove_node a_ldn_yuzu_remove_node
#define vsock_deliver a_vsock_deliver
#define vsock_dump_sockets a_vsock_dump_sockets
#define vsock_network_down a_vsock_network_down
#define vsock_peer_gone a_vsock_peer_gone
// nn::ldn (local wireless play) over IP. The game that creates a network (the hub's host, an "access point") listens
// on a TCP port (ini [Multiplayer] Port); the others ("stations") find it with Scan - a LAN broadcast plus the
// addresses in ini [Multiplayer] Join - and Connect to it. Each station keeps that one connection: the host hands
// out node numbers and addresses (host n = 1; native backend 169.254.x.n, yuzu/eden backend keeps the room's
// 192.168 fake IP end to end under route A), sends the network's NetworkInfo whenever it changes
// (players joining or leaving, the hub's advertise data), and relays the game's packets between the players
// (net.h, vsock.c). Only the host needs a reachable port.
//
// Internet hubs (ini [Multiplayer] Server, server/ in the repository): with a hub server, a created hub is also listed
// there, for players with the same matchmaking key (ini Key, empty: public) and port version, and Scan adds the
// server's hubs to the LAN's. Joining one goes through the server, which splices the player's connection to one the
// host opens for it: the same link as a direct connection, so nobody forwards a port. Game packets go by UDP through
// the server too ("MHGR" relay prefix), else through the link.
//
// Link frames: u32 size (of what follows), u8 type, payload. Structures are the SDK's (sizes and offsets below).
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#include <string.h>

#include "../../updater/updater.h"  // (sha256)
#include "../config.h"
#include "../cheats.h"
#include "../modorder.h"
int mods_loaded(const char **out, int max);
#include "../hle.h"
#undef HLE_FUNC
#define HLE_FUNC(sym, fn) void fn(Cpu *c)
#include "../kernel.h"
#include "../overlay.h"
#include "../settings_locale.h"
#include "net.h"
#include "yuzu_room.h"

#ifdef _WIN32
typedef SOCKET hsock;
#define BADSOCK INVALID_SOCKET
#define hclose closesocket
static void hnet_init(void) {
    static int done;
    if (!done) { WSADATA w; WSAStartup(MAKEWORD(2, 2), &w); done = 1; }
}
static void hset_nonblock(hsock s, bool on) { u_long v = on; ioctlsocket(s, FIONBIO, &v); }
static void hset_timeout(hsock s, int ms) {
    DWORD v = (DWORD)ms;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&v, sizeof v);
}
#else
typedef int hsock;
#define BADSOCK (-1)
#define hclose close
static void hnet_init(void) {}
static void hset_nonblock(hsock s, bool on) {
    int f = fcntl(s, F_GETFL);
    fcntl(s, F_SETFL, on ? f | O_NONBLOCK : f & ~O_NONBLOCK);
}
static void hset_timeout(hsock s, int ms) {
    struct timeval tv = {ms / 1000, (ms % 1000) * 1000};
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
}
#endif

// ---- SDK structures (bytes)
#define NETINFO_SIZE 0x480
enum {
    NI_LOCAL_COMM_ID = 0x00, NI_SCENE_ID = 0x0A, NI_SESSION_ID = 0x10, NI_BSSID = 0x20, NI_SSID = 0x26,
    NI_CHANNEL = 0x48, NI_LINK_LEVEL = 0x4A, NI_NETWORK_TYPE = 0x4B, NI_SEC_PARAM = 0x50, NI_SEC_MODE = 0x60,
    NI_ACCEPT_POLICY = 0x62, NI_NODE_MAX = 0x66, NI_NODE_COUNT = 0x67, NI_NODES = 0x68, NI_ADV_SIZE = 0x26A,
    NI_ADV = 0x26C, NI_AUTH_ID = 0x478,
};
#define NODE_SIZE 0x40
enum { NODE_IP = 0x00, NODE_MAC = 0x04, NODE_ID = 0x0A, NODE_CONNECTED = 0x0B, NODE_NAME = 0x0C, NODE_LCV = 0x2E };
#define MAX_NODES 8
#define ADV_MAX 0x180
// NetworkConfig (0x20): IntentId 0x10, u16 channel, u8 node count max, u8 -, u16 local communication version
// SecurityConfig (0x44): u16 mode, u16 passphrase size, passphrase[0x40]; UserConfig (0x30): user name[0x21]
// SecurityParameter (0x20): data[0x10], session id[0x10]
// ScanFilter (0x60): NetworkId 0x20, u32 network type, bssid[6], ssid 0x22, -[0x10], u32 flags
enum { SF_LOCAL_COMM_ID = 1, SF_SESSION_ID = 2, SF_NETWORK_TYPE = 4, SF_BSSID = 8, SF_SSID = 0x10, SF_SCENE_ID = 0x20 };

enum { ST_NONE, ST_INITIALIZED, ST_ACCESS_POINT, ST_AP_CREATED, ST_STATION, ST_STATION_CONNECTED, ST_ERROR };
enum { DR_NONE, DR_BY_USER, DR_BY_SYSTEM, DR_DESTROYED_BY_USER, DR_DESTROYED_BY_SYSTEM, DR_REJECTED, DR_SIGNAL_LOST };
#define LDN_RESULT(d) MAKE_RESULT(203, d)
#define R_INVALID_STATE LDN_RESULT(32)
#define R_CONNECT_FAILURE LDN_RESULT(64)
#define R_CONNECT_NOT_FOUND LDN_RESULT(65)
#define R_CONNECT_TIMEOUT LDN_RESULT(66)
#define R_CONNECT_REJECTED LDN_RESULT(67)
#define R_VERSION_TOO_LOW LDN_RESULT(113)
#define R_VERSION_TOO_HIGH LDN_RESULT(114)
#define R_TOO_MANY_PLAYERS LDN_RESULT(144)

// ---- link protocol
#define PROTO_MAGIC "MHGL"
#define PROTO_VERSION 3
enum { F_HELLO = 1, F_INFO, F_WELCOME, F_REFUSE, F_PACKET, F_DESTROY, F_AUX };  // F_AUX: the port's own messages (emsync.c, hle/hpscale.c)
typedef struct {
    char magic[4];
    uint16_t version;
    uint8_t scan_only, pad;
    uint16_t lcv;
    uint8_t mac[6];
    char name[0x21];
    uint8_t pad2[3];
} Hello;
#define MAX_FRAME (0x10000 + 64)

// The game's packets go by UDP when it gets through (Pia, the game's network library, expects datagrams: over TCP
// one lost packet would hold up everything behind it): datagrams "MHGD" + token + kind [+ VPacket + data] between
// a station and the host's port. A station says hello every 2 s (keeping NAT mappings open), the host answers;
// without UDP (blocked, not forwarded) or after 15 s without any, the packets go through the TCP link instead.
#define UDP_MAGIC "MHGD"
enum { U_DATA = 0, U_HELLO, U_HELLO_ACK };
typedef struct { char magic[4]; uint32_t token; uint8_t kind, pad[3]; } UHdr;
#define UDP_MAX_PAYLOAD 8192
#define UDP_SILENCE_NS 15000000000ull

// The hub server (server/server.go has the protocol): control frames like the link's; requests start with a header
// "MHGS", u16 LOBBY_PROTO, u16 PROTO_VERSION, room[16] (the matchmaking key's hash).
#define LOBBY_PROTO 1
#define LOBBY_PORT 39510
#define LOBBY_HEADER 24
enum { S_LIST = 1, S_HOST, S_ATTACH, S_JOIN, S_UPDATE, S_PING, S_HUBS = 16, S_HOSTED, S_INCOMING, S_SPLICED, S_ERROR };
enum { SE_NOT_FOUND = 1, SE_NO_ANSWER, SE_BUSY, SE_VERSION };
#define LOBBY_PING_NS 15000000000ull
#define RELAY_MAGIC "MHGR"
#define RELAY_PREFIX 16  // magic, u32 pair, u64 secret

typedef struct {
    hsock s;
    pthread_mutex_t wmu;  // one writer at a time; s is closed only with it held (alive cleared first)
    pthread_t th;
    bool alive, has_thread, virt;  // virt: no real socket — the link rides the yuzu ENet room
    uint32_t ip;
    uint32_t token;               // UDP: identifies the station's datagrams
    struct sockaddr_in uaddr;     // host side: where the station's datagrams come from
    volatile bool udp_up;
    volatile uint64_t udp_rx_ns;  // last datagram from the other end
    uint32_t relay_pair;          // through the hub server (0: direct): its pair id and our secret for UDP
    uint64_t relay_secret;
} Link;

static struct {
    pthread_mutex_t mu;
    int state, reason;
    uint8_t info[NETINFO_SIZE];
    uint32_t own_ip, subnet;
    // Cached own station slot: a SyncNetwork回灌 snapshot echoes every member including us, so the local
    // table drops our own IP to avoid a ghost remote node; these fields let us rebuild our own slot afterwards.
    uint32_t own_slot;
    uint8_t own_mac[6];
    uint8_t own_name[0x20];
    uint16_t own_lcv;
    uint8_t own_yhost[4];
    uint8_t mac[6];
    uint8_t adv[ADV_MAX];
    uint32_t adv_size;
    int accept_policy;
    uint16_t lcv;
    KEvent *ev;
    uint32_t ev_r;
    // host
    hsock listen_s, disc_s;
    pthread_t host_th;
    bool hosting;
    int port;  // [Multiplayer] Port as it was when this hub started (a Save changes the next hub's, not this one's)
    Link nodes[MAX_NODES];  // [0] unused (the host itself)
    // station
    Link up;
    hsock us;  // UDP socket connected to the host
    pthread_t uth;
    volatile bool uth_run;
    // host: the hub's listing on the hub server
    pthread_t lobby_th;
    volatile bool lobby_run, lobby_dirty;  // dirty: the NetworkInfo changed, send it
    struct sockaddr_in lobby_addr;
} L = {.mu = PTHREAD_MUTEX_INITIALIZER, .listen_s = BADSOCK, .disc_s = BADSOCK, .us = BADSOCK};

// Scan results: where each found network's host is (hub: on the hub server at addr, 0: the host's own address).
#define MAX_FOUND 32
#define YUZU_HUB_MARK UINT64_MAX
static struct { uint8_t bssid[6], session[16]; struct sockaddr_in addr; uint64_t hub; uint8_t yhost[4]; uint8_t info[NETINFO_SIZE]; } found[MAX_FOUND];
static int nfound;

static void signal_change(void) {
    if (!L.ev) return;
    pthread_mutex_lock(&g_klock);
    kernel_signal(L.ev);
    pthread_mutex_unlock(&g_klock);
}

static void rand_bytes(void *p, size_t n) {
    for (size_t i = 0; i < n; i++) ((uint8_t *)p)[i] = (uint8_t)arc4random();
}
static const char *ipstr(uint32_t ip) {
    static __thread char b[2][20];
    static __thread int k;
    char *s = b[k++ & 1];
    snprintf(s, 20, "%u.%u.%u.%u", ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
    return s;
}
static uint8_t *node_at(uint8_t *info, int i) { return info + NI_NODES + i * NODE_SIZE; }
static uint16_t rd16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static uint32_t rd32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static void wr16(uint8_t *p, uint16_t v) { memcpy(p, &v, 2); }
static void wr32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }
static uint64_t rd64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }
// Remote NodeInfo IPs arrive in mixed endianness: eden host nodes are little-endian stored, other Hunter
// nodes are big-endian network order (c0 a8 x y). Detect the eden 192.168 prefix in the first two bytes and
// normalize to the internal u32 order (same as ipstr()).
static uint32_t rd_node_ip(const uint8_t *p) {
    if (p[0] == 0xC0 && p[1] == 0xA8)
        return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
    return rd32(p);
}

// A NetworkInfo from the network (LAN, hub server, host), before the game sees it: the game trusts it as it came from
// the system. Counts and sizes in range, strings terminated, node ids = their index (free entries all zero, as ours).
static bool info_sane(uint8_t *info) {
    uint8_t max = info[NI_NODE_MAX];
    if (info[NI_SSID] > 32 || max < 1 || max > MAX_NODES || info[NI_NODE_COUNT] < 1 || rd16(info + NI_ADV_SIZE) > ADV_MAX)
        return false;
    info[NI_SSID + 0x21] = 0;
    // Count actually connected slots (matches eden UpdateNodes: node_count = connected stations + own slot),
    // NOT the highest occupied slot index: a dropped player leaves a hole, and a "highest slot + 1" count would
    // make the game walk past an empty offline slot as if it were a member.
    uint8_t n = 0;
    for (int i = 0; i < MAX_NODES; i++) {
        uint8_t *nd = node_at(info, i);
        if (!nd[NODE_CONNECTED]) { memset(nd, 0, NODE_SIZE); continue; }
        nd[NODE_CONNECTED] = 1;
        nd[NODE_ID] = (uint8_t)i;
        nd[NODE_NAME + 0x20] = 0;
        n++;
    }
    if (n == 0) n = 1;  // empty table: keep our own slot
    if (n > max) n = max;
    info[NI_NODE_COUNT] = n;
    return true;
}

static void dump_netinfo(const char *tag, const uint8_t *info) {
    uint64_t intent; memcpy(&intent, info + NI_LOCAL_COMM_ID, 8);
    char sid[33] = {0};
    for (int k = 0; k < 8; k++) snprintf(sid + k * 2, 3, "%02x", info[NI_SESSION_ID + k]);
    char ss[33] = {0}; uint8_t sl = info[NI_SSID]; if (sl > 32) sl = 32;
    memcpy(ss, info + NI_SSID + 1, sl);
    LOG("[ldn] %s intent=%016llx scene=%u session=%s ssid='%s' ch=%u type=%u sec=%u accept=%u nodes=%u/%u adv=%u\n",
        tag, (unsigned long long)intent, rd16(info + NI_SCENE_ID), sid, ss,
        rd16(info + NI_CHANNEL), info[NI_NETWORK_TYPE], rd16(info + NI_SEC_MODE),
        info[NI_ACCEPT_POLICY], info[NI_NODE_COUNT], info[NI_NODE_MAX], rd16(info + NI_ADV_SIZE));
    char sec[33] = {0};
    for (int k = 0; k < 16; k++) snprintf(sec + k * 2, 3, "%02x", info[NI_SEC_PARAM + k]);
    char bssid[13] = {0};
    for (int k = 0; k < 6; k++) snprintf(bssid + k * 2, 3, "%02x", info[NI_BSSID + k]);
    uint64_t auth; memcpy(&auth, info + NI_AUTH_ID, 8);
    int advn = rd16(info + NI_ADV_SIZE) > 32 ? 32 : rd16(info + NI_ADV_SIZE);
    char adv[65] = {0};
    for (int k = 0; k < advn; k++) snprintf(adv + k * 2, 3, "%02x", info[NI_ADV + k]);
    LOG("[ldn] %s bssid=%s auth=%016llx sec_param=%s adv_head=%s\n", tag, bssid,
        (unsigned long long)auth, sec, adv);
    for (int k = 0; k < MAX_NODES; k++) {
        uint8_t *nd = node_at((uint8_t *)info, k);
        if (nd[NODE_CONNECTED]) {
            char nm[0x21] = {0}; memcpy(nm, nd + NODE_NAME, 0x20);
            char mac[13] = {0};
            for (int j = 0; j < 6; j++) snprintf(mac + j * 2, 3, "%02x", nd[NODE_MAC + j]);
            char nhex[65] = {0};
            for (int j = 0; j < 0x20; j++) snprintf(nhex + j * 2, 3, "%02x", nd[NODE_NAME + j]);
            LOG("[ldn]   node[%d] ip=%s id=%u conn=%u lcv=%04x mac=%s name=%.20s iphex=%02x%02x%02x%02x namehex=%s\n",
                k, ipstr(rd_node_ip(nd + NODE_IP)), nd[NODE_ID], nd[NODE_CONNECTED], rd16(nd + NODE_LCV),
                mac, nm, nd[NODE_IP], nd[NODE_IP + 1], nd[NODE_IP + 2], nd[NODE_IP + 3], nhex);
        }
    }
}

#define ONCE(...) do { static int once_; if (!once_++) LOG(__VA_ARGS__); } while (0)

// ---- frames
static bool send_all(hsock s, const void *b, size_t n) {
    for (const char *p = b; n;) {
        int k = send(s, p, (int)n, 0);
        if (k <= 0) return false;
        p += k, n -= (size_t)k;
    }
    return true;
}
static bool recv_all(hsock s, void *b, size_t n) {
    for (char *p = b; n;) {
        int k = recv(s, p, (int)n, 0);
        if (k <= 0) return false;
        p += k, n -= (size_t)k;
    }
    return true;
}
static bool frame_send(hsock s, uint8_t type, const void *a, uint32_t alen, const void *b, uint32_t blen) {
    uint8_t h[5];
    uint32_t size = 1 + alen + blen;
    memcpy(h, &size, 4);
    h[4] = type;
    return send_all(s, h, 5) && (!alen || send_all(s, a, alen)) && (!blen || send_all(s, b, blen));
}
static bool link_send(Link *l, uint8_t type, const void *a, uint32_t alen, const void *b, uint32_t blen) {
    pthread_mutex_lock(&l->wmu);
    bool ok = l->alive && frame_send(l->s, type, a, alen, b, blen);
    pthread_mutex_unlock(&l->wmu);
    return ok;
}
// -1: closed / error; else the payload size (buf holds MAX_FRAME bytes)
static int frame_recv(hsock s, uint8_t *type, uint8_t *buf) {
    uint32_t size;
    if (!recv_all(s, &size, 4) || size < 1 || size > MAX_FRAME + 1 || !recv_all(s, type, 1)) return -1;
    return recv_all(s, buf, size - 1) ? (int)size - 1 : -1;
}
static void link_close(Link *l) {  // (caller: not holding L.mu if l has a thread to join)
    pthread_mutex_lock(&l->wmu);
    if (l->alive) {
        l->alive = false;
        if (!l->virt) { shutdown(l->s, 2); hclose(l->s); }
    }
    pthread_mutex_unlock(&l->wmu);
}

static hsock connect_to(const struct sockaddr_in *a, int timeout_ms) {
    hsock s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == BADSOCK) return BADSOCK;
    hset_nonblock(s, true);
    connect(s, (const struct sockaddr *)a, sizeof *a);
    fd_set w, e;
    FD_ZERO(&w);
    FD_ZERO(&e);
    FD_SET(s, &w);
    FD_SET(s, &e);
    struct timeval tv = {timeout_ms / 1000, (timeout_ms % 1000) * 1000};
    int err = 1;
    socklen_t el = sizeof err;
    if (select((int)s + 1, NULL, &w, &e, &tv) <= 0 || !FD_ISSET(s, &w) ||
        getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&err, &el) || err) {
        hclose(s);
        return BADSOCK;
    }
    hset_nonblock(s, false);
    int one = 1;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof one);
    return s;
}

// Through the hub server, a datagram starts with "MHGR", the pair and our secret; the server passes on the rest.
static uint32_t relay_prefix(uint8_t *buf, const Link *l) {
    if (!l->relay_pair) return 0;
    memcpy(buf, RELAY_MAGIC, 4);
    wr32(buf + 4, l->relay_pair);
    memcpy(buf + 8, &l->relay_secret, 8);
    return RELAY_PREFIX;
}
// The host tells the server where its end of a relayed link is (until the station's datagrams come through).
static void relay_register(hsock s, const Link *l) {
    uint8_t buf[RELAY_PREFIX];
    sendto(s, (const char *)buf, (int)relay_prefix(buf, l), 0, (const struct sockaddr *)&l->uaddr, sizeof l->uaddr);
}

// "host[:port]" (port: def without one) -> its IPv4 address
static bool resolve_host(const char *text, int def, struct sockaddr_in *out) {
    char host[256];
    int port = def;
    snprintf(host, sizeof host, "%s", text);
    char *colon = strrchr(host, ':');
    if (colon) { *colon = 0; port = atoi(colon + 1); }
    struct addrinfo hints = {0}, *res = NULL;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (port < 1 || port > 65535 || getaddrinfo(host, NULL, &hints, &res) || !res) return false;
    *out = *(struct sockaddr_in *)res->ai_addr;
    out->sin_port = htons((uint16_t)port);
    freeaddrinfo(res);
    return true;
}

// One datagram on link l: header [+ packet]. to = NULL: s is connected (a station's socket).
static bool udp_send(hsock s, const struct sockaddr_in *to, const Link *l, uint8_t kind, const VPacket *p,
                     const void *data, uint32_t len) {
    uint8_t buf[RELAY_PREFIX + sizeof(UHdr) + sizeof(VPacket) + UDP_MAX_PAYLOAD];
    if (len > UDP_MAX_PAYLOAD) return false;
    UHdr h = {{0}, l->token, kind, {0}};
    memcpy(h.magic, UDP_MAGIC, 4);
    uint32_t n = relay_prefix(buf, l);
    memcpy(buf + n, &h, sizeof h);
    n += sizeof h;
    if (p) {
        memcpy(buf + n, p, sizeof *p);
        n += sizeof *p;
        if (len) memcpy(buf + n, data, len);
        n += len;
    }
    int k = to ? sendto(s, (const char *)buf, (int)n, 0, (const struct sockaddr *)to, sizeof *to)
               : send(s, (const char *)buf, (int)n, 0);
    return k == (int)n;
}

static Hello make_hello(bool scan_only, const uint8_t *user_name) {
    Hello h = {0};
    memcpy(h.magic, PROTO_MAGIC, 4);
    h.version = PROTO_VERSION;
    h.scan_only = scan_only;
    h.lcv = L.lcv;
    memcpy(h.mac, L.mac, 6);
    if (user_name) memcpy(h.name, user_name, 0x20);
    return h;
}

// ---- the virtual network's packets (vsock.c -> here)
uint32_t ldn_own_ip(void) { return L.own_ip; }
uint32_t ldn_broadcast_ip(void) { return L.subnet ? L.subnet | 0xFF : 0xFFFFFFFFu; }
static uint64_t g_pause_net_left_ns;
bool a_ldn_offline(void) {
    int state = __atomic_load_n(&L.state, __ATOMIC_ACQUIRE);
    uint64_t left = __atomic_load_n(&g_pause_net_left_ns, __ATOMIC_ACQUIRE);
    return (state == ST_NONE || state == ST_INITIALIZED) && (!left || plat_now_ns()-left >= 15000000000ull);
}
bool ldn_net_up(void) { return L.state == ST_AP_CREATED || L.state == ST_STATION_CONNECTED; }
bool ldn_hosting(void) { return L.state == ST_AP_CREATED; }
bool a_ldn_has_peer(uint32_t wanted){
    bool found=false;pthread_mutex_lock(&L.mu);
    if(ldn_net_up())for(int i=0;i<MAX_NODES;i++){
        uint8_t*nd=node_at(L.info,i);
        if(nd[NODE_CONNECTED]&&rd32(nd+NODE_IP)==wanted&&wanted!=L.own_ip)found=true;
    }
    pthread_mutex_unlock(&L.mu);return found;
}
uint32_t a_ldn_trial_peer(void) {
    uint32_t peer=0;unsigned count=0;
    pthread_mutex_lock(&L.mu);
    if(ldn_net_up())for(int i=0;i<MAX_NODES;i++) {
        uint8_t *nd=node_at(L.info,i);uint32_t ip=rd32(nd+NODE_IP);
        if(nd[NODE_CONNECTED] && ip && ip!=L.own_ip){peer=ip;count++;}
    }
    pthread_mutex_unlock(&L.mu);
    return count==1?peer:0;
}

bool ldn_party(int *n, int *max, char *id, size_t size) {
    pthread_mutex_lock(&L.mu);
    bool up = ldn_net_up();
    if (up) {
        *n = L.info[NI_NODE_COUNT], *max = L.info[NI_NODE_MAX];
        Sha256 h;  // (a hash of the session id: Discord shows the party id to others, the network's own id stays here)
        char hex[65];
        sha256_init(&h);
        sha256_update(&h, "mhgu-party", 10);
        sha256_update(&h, L.info + NI_SESSION_ID, 16);
        sha256_hex(&h, hex);
        snprintf(id, size, "%.32s", hex);
    }
    pthread_mutex_unlock(&L.mu);
    return up;
}

static bool udp_usable(const Link *l) { return l->udp_up && plat_now_ns() - l->udp_rx_ns < UDP_SILENCE_NS; }

// Host: deliver to the host's own sockets and/or forward to the stations (from: the sending node, 0 = the host).
static void host_route(int from, const VPacket *p, const void *data, uint32_t len) {
    bool all = p->dst_ip == ldn_broadcast_ip() || p->dst_ip == 0xFFFFFFFFu;
    if (all || p->dst_ip == L.own_ip) vsock_deliver(p, data, len);
    for (int i = 1; i < MAX_NODES; i++) {
        Link *l = &L.nodes[i];
        if (i == from || !l->alive || !(all || l->ip == p->dst_ip)) continue;
        hsock ds = L.disc_s;
        if (!(ds != BADSOCK && udp_usable(l) && udp_send(ds, &l->uaddr, l, U_DATA, p, data, len)))
            link_send(l, F_PACKET, p, sizeof *p, data, len);
    }
}

void ldn_send(const VPacket *p, const void *data, uint32_t len) {
    if(quest_B_entry_blocks_native()&&!(p->proto==VPROTO_UDP&&
        ((p->src_port==47321&&p->dst_port==47321)||(p->src_port==47322&&p->dst_port==47322))))return;
    // fix220: bounded local diagnostic. Header bytes are evidence, not decoded message IDs.


    if (yuzu_active()) {  // second backend: the virtual packet goes out over the yuzu ENet room, not the Go hub link
        bool all = p->dst_ip == ldn_broadcast_ip() || p->dst_ip == 0xFFFFFFFFu;
        if (all || p->dst_ip == L.own_ip) vsock_deliver(p, data, len);  // (broadcast/loopback still local)
        if (p->dst_ip != L.own_ip) yuzu_send_packet(p, data, len);
        return;
    }
    if (L.state == ST_AP_CREATED) { host_route(0, p, data, len); return; }
    if (L.state != ST_STATION_CONNECTED) return;
    bool all = p->dst_ip == ldn_broadcast_ip() || p->dst_ip == 0xFFFFFFFFu;
    if (all || p->dst_ip == L.own_ip) vsock_deliver(p, data, len);  // (a broadcast reaches the sender too)
    if (p->dst_ip == L.own_ip) return;
    hsock us = L.us;
    if (!(us != BADSOCK && udp_usable(&L.up) && udp_send(us, NULL, &L.up, U_DATA, p, data, len)))
        link_send(&L.up, F_PACKET, p, sizeof *p, data, len);
}

// The port's own messages to every other game in the network (reliable, in order: the TCP link).
void ldn_send_aux(const void *data, uint32_t len) {
    if (L.state == ST_AP_CREATED) {
        for (int i = 1; i < MAX_NODES; i++)
            if (L.nodes[i].alive) link_send(&L.nodes[i], F_AUX, data, len, NULL, 0);
    } else if (L.state == ST_STATION_CONNECTED) {
        link_send(&L.up, F_AUX, data, len, NULL, 0);
    }
}

// ---- MHGU_LDN_LAG=<ms>: received packets wait that long before they go on (testing high ping: set it on both
// ends, the round trip grows by twice the value). Kept in arrival order by one delivery thread.
typedef struct Delayed { struct Delayed *next; uint64_t due; int from; VPacket p; uint32_t len; uint8_t data[]; } Delayed;
static Delayed *lag_head, *lag_tail;
static pthread_mutex_t lag_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t lag_cv = PTHREAD_COND_INITIALIZER;

static void *lag_thread(void *arg) {
    (void)arg;
    pthread_mutex_lock(&lag_mu);
    for (;;) {
        while (!lag_head) pthread_cond_wait(&lag_cv, &lag_mu);
        Delayed *d = lag_head;
        uint64_t now = plat_now_ns();
        if (now < d->due) {
            pthread_mutex_unlock(&lag_mu);
            plat_sleep_until_ns(d->due);
            pthread_mutex_lock(&lag_mu);
            continue;
        }
        lag_head = d->next;
        if (!lag_head) lag_tail = NULL;
        pthread_mutex_unlock(&lag_mu);
        if (d->from > 0) host_route(d->from, &d->p, d->data, d->len);
        else vsock_deliver(&d->p, d->data, d->len);
        free(d);
        pthread_mutex_lock(&lag_mu);
    }
    return NULL;
}

// A packet from the link: from = the sending station (host side) or 0 (a station: from the host).
// MHGU_LDN_LOSS=<percent>: that share of the received game packets is dropped (testing a lossy connection).
static void link_received(int from, const VPacket *p, const void *data, uint32_t len) {
    static int lag_ms = -1, loss_pct;
    if (lag_ms < 0) {
        const char *e = getenv("MHGU_LDN_LAG");
        lag_ms = e ? atoi(e) : 0;
        if (lag_ms > 0) {
            pthread_t t;
            pthread_create(&t, NULL, lag_thread, NULL);
            LOG("[ldn] MHGU_LDN_LAG: received packets are held back %d ms\n", lag_ms);
        }
        if ((e = getenv("MHGU_LDN_LOSS")) && atoi(e) > 0) {
            loss_pct = atoi(e);
            LOG("[ldn] MHGU_LDN_LOSS: dropping %d%% of the received packets\n", loss_pct);
        }
    }
    if (loss_pct && (int)(arc4random() % 100) < loss_pct) return;
    if (lag_ms <= 0) {
        if (from > 0) host_route(from, p, data, len);
        else vsock_deliver(p, data, len);
        return;
    }
    Delayed *d = malloc(sizeof *d + len);
    if (!d) return;
    d->next = NULL, d->due = plat_now_ns() + (uint64_t)lag_ms * 1000000ull, d->from = from, d->p = *p, d->len = len;
    memcpy(d->data, data, len);
    pthread_mutex_lock(&lag_mu);
    if (lag_tail) lag_tail->next = d; else lag_head = d;
    lag_tail = d;
    pthread_cond_signal(&lag_cv);
    pthread_mutex_unlock(&lag_mu);
}

// ---- yuzu room backend hooks (runtime/net/yuzu_room.c): feed adapted packets/info into the native state.
void ldn_yuzu_deliver(const VPacket *p, const void *data, uint32_t len) {
    link_received(0, p, data, len);
}

void ldn_yuzu_info(const uint8_t *info, uint32_t size) {
    if (size != NETINFO_SIZE || !info) return;
    pthread_mutex_lock(&L.mu);
    uint8_t snap[NETINFO_SIZE];
    memcpy(snap, info, NETINFO_SIZE);
    // Reject a malformed remote snapshot before it touches the local table: keep prior state instead of a
    // count/size/name field the game could walk past.
    if (!info_sane(snap)) {
        pthread_mutex_unlock(&L.mu);
        LOG("[ldn] yuzu SyncNetwork rejected: malformed snapshot max=%u n=%u ssid=%u adv=%u\n",
            snap[NI_NODE_MAX], snap[NI_NODE_COUNT], snap[NI_SSID], rd16(snap + NI_ADV_SIZE));
        signal_change();
        return;
    }
    memcpy(L.info, snap, NETINFO_SIZE);
    // The host's SyncNetwork snapshot echoes every member, including us: drop our own room IP so it does not
    // come back as a remote ghost node, then recompute the connected count.
    if (L.own_ip) {
        uint8_t n = 0;
        for (int k = 0; k < MAX_NODES; k++) {
            uint8_t *nk = node_at(L.info, k);
            if (!nk[NODE_CONNECTED]) continue;
            if (rd32(nk + NODE_IP) == L.own_ip) { memset(nk, 0, NODE_SIZE); continue; }
            n++;
        }
        // Rebuild our own station slot from the cached own entry: standard eden leaves the local own row in
        // the table after OnSyncNetwork; dropping it made the count go 2/4 -> 1/4 and the other side saw us
        // leave. Pick the cached slot unless it is occupied, then fall back to the first free slot.
        if (L.own_slot && L.own_mac[0] != 0) {
            int slot = L.own_slot;
            if (slot < 1 || slot >= MAX_NODES || node_at(L.info, slot)[NODE_CONNECTED]) {
                slot = -1;
                for (int k = 0; k < MAX_NODES; k++)
                    if (!node_at(L.info, k)[NODE_CONNECTED]) { slot = k; break; }
            }
            if (slot >= 1 && slot < MAX_NODES) {
                uint8_t *nd = node_at(L.info, slot);
                memset(nd, 0, NODE_SIZE);
                wr32(nd + NODE_IP, L.own_ip);
                memcpy(nd + NODE_MAC, L.own_mac, 6);
                nd[NODE_ID] = (uint8_t)slot;
                nd[NODE_CONNECTED] = 1;
                memcpy(nd + NODE_NAME, L.own_name, 0x20);
                wr16(nd + NODE_LCV, L.own_lcv);
                n++;
            }
        }
        L.info[NI_NODE_COUNT] = n;
    }
    info_sane(L.info);  // re-normalize after dropping our own ghost entry
    dump_netinfo("yuzu SyncNetwork", L.info);
    LOG("[ldn] yuzu SyncNetwork: nodes=%u/%u\n", L.info[NI_NODE_COUNT], L.info[NI_NODE_MAX]);
    pthread_mutex_unlock(&L.mu);
    vsock_dump_sockets("yuzu SyncNetwork reapply");
    signal_change();
}

// Crash-time best-effort snapshot of the local node table, called from the fault handler. No lock: if the
// crashing thread held L.mu, taking it here would deadlock; a torn read of a few bytes beats hanging in the
// handler. Lets the next crash log show exactly which slots/names/IPs were in the table at fault time.
void ldn_crash_dump_table(void) {
    uint8_t snap[NETINFO_SIZE];
    memcpy(snap, L.info, NETINFO_SIZE);
    dump_netinfo("crash table", snap);
    fflush(stderr);
}

// Diagnostic: dump a received 0x480 NetworkInfo (ScanResp/SyncNetwork) node table without touching local state.
void ldn_yuzu_log_netinfo(const uint8_t *info, uint32_t size, const char *tag) {
    if (size != NETINFO_SIZE || !info) return;
    dump_netinfo(tag, info);
}

void ldn_yuzu_down(void) {
    LOG("[ldn] yuzu DestroyNetwork\n");
    vsock_network_down();
}

// Route A (line-jia): the internal LDN stack keeps the eden/yuzu fake IPs (192.168.i.j) end to end; there is
// no second 169.254 native segment anymore. These helpers are identity now, kept so the existing call sites
// stay unchanged: node IPs cross the ENet room and the vsock/endpoint layer byte-for-byte, no prefix swap.
// All IPs here are internal u32 in the same "big-endian printed" order as ipstr() (first octet in the high
// byte); rd32/wr32 do the little-endian store/load.
static uint32_t eden_u32_to_native(uint32_t e) { return e; }
// Reverse: kept for the outbound LdnConnect NodeInfo IP; identity under route A.
static uint32_t native_u32_to_eden(uint32_t m) { return m; }

// LdnConnect: register a remote player's NodeInfo (0x40) into the local NetworkInfo node table, so the game's
// GetNetworkInfo sees the other hunters. Slot follows the node's own id; matched by IP, else first free slot.
void ldn_yuzu_add_node(const uint8_t *node, uint32_t size) {
    if (!node || size < NODE_SIZE) return;
    pthread_mutex_lock(&L.mu);
    // A SyncNetwork (0x480) normally seeds the local info first; if it has not, give it a minimal valid shape.
    if (L.info[NI_NODE_MAX] < 1 || L.info[NI_NODE_MAX] > MAX_NODES) {
        L.info[NI_NODE_MAX] = MAX_NODES;
        L.info[NI_NODE_COUNT] = 1;
    }
    uint32_t nip_u32 = eden_u32_to_native(rd_node_ip(node + NODE_IP));
    // Reject a malformed remote node before it touches the local table: a row that is not marked connected,
    // carries a zero IP, or an all-zero MAC would otherwise sit in the table with connected=1 and be walked
    // by the game as a member object (the crash's 3rd-table-entry bad-pointer class).
    bool mac_zero = !node[NODE_MAC] && !node[NODE_MAC + 1] && !node[NODE_MAC + 2] &&
                    !node[NODE_MAC + 3] && !node[NODE_MAC + 4] && !node[NODE_MAC + 5];
    if (!node[NODE_CONNECTED] || nip_u32 == 0 || mac_zero) {
        static int bad_node = 0;
        if (++bad_node <= 8)
            LOG("[ldn] yuzu add node rejected: conn=%u ip=%s mac_zero=%d\n",
                node[NODE_CONNECTED], ipstr(nip_u32), (int)mac_zero);
        pthread_mutex_unlock(&L.mu);
        return;
    }
    // Our own station entry must never be re-added as a remote node by a later SyncNetwork/Connect echo.
    if (L.own_ip && nip_u32 == L.own_ip) { pthread_mutex_unlock(&L.mu); return; }
    int slot = node[NODE_ID];
    if (slot < 1 || slot >= MAX_NODES) {  // no usable id: match an existing slot by mapped IP, else first free
        slot = -1;
        for (int i = 1; i < MAX_NODES; i++) {
            uint8_t *nd = node_at(L.info, i);
            if (nd[NODE_CONNECTED] && rd32(nd + NODE_IP) == nip_u32) { slot = i; break; }
        }
        if (slot < 0)
            for (int i = 1; i < MAX_NODES; i++)
                if (!node_at(L.info, i)[NODE_CONNECTED]) { slot = i; break; }
    }
    if (slot >= 1 && slot < MAX_NODES) {
        uint8_t *nd = node_at(L.info, slot);
        // Never overwrite our own station entry: if the id-chosen slot already holds our own IP, put the
        // remote node in a free slot instead (host and later-joining hunters can land on the same slot our
        // local station took at connect time).
        if (nd[NODE_CONNECTED] && rd32(nd + NODE_IP) == L.own_ip) {
            slot = -1;
            for (int i = 1; i < MAX_NODES; i++)
                if (!node_at(L.info, i)[NODE_CONNECTED]) { slot = i; break; }
            if (slot < 0) { pthread_mutex_unlock(&L.mu); return; }
            nd = node_at(L.info, slot);
        }
        memset(nd, 0, NODE_SIZE);
        wr32(nd + NODE_IP, nip_u32);
        memcpy(nd + NODE_MAC, node + NODE_MAC, 6);
        nd[NODE_ID] = (uint8_t)slot;
        nd[NODE_CONNECTED] = 1;
        memcpy(nd + NODE_NAME, node + NODE_NAME, 0x20);
        wr16(nd + NODE_LCV, rd16(node + NODE_LCV));
        if (L.info[NI_NODE_COUNT] < slot + 1) L.info[NI_NODE_COUNT] = (uint8_t)(slot + 1);
        info_sane(L.info);
        LOG("[ldn] yuzu add node slot=%d %.32s ip=%s (count=%u)\n", slot, nd + NODE_NAME,
            ipstr(nip_u32), L.info[NI_NODE_COUNT]);
    }
    pthread_mutex_unlock(&L.mu);
    signal_change();
}

// LdnDisconnect: drop that remote node from the local table, then recompute the connected count.
void ldn_yuzu_remove_node(const uint8_t *node, uint32_t size) {
    if (!node || size < NODE_SIZE) return;
    pthread_mutex_lock(&L.mu);
    uint32_t nip_u32 = eden_u32_to_native(rd_node_ip(node + NODE_IP));
    int slot = node[NODE_ID];
    if (slot < 1 || slot >= MAX_NODES) {
        for (int i = 1; i < MAX_NODES; i++) {
            uint8_t *nd = node_at(L.info, i);
            if (nd[NODE_CONNECTED] && rd32(nd + NODE_IP) == nip_u32) { slot = i; break; }
        }
    }
    if (slot >= 1 && slot < MAX_NODES) {
        LOG("[ldn] yuzu remove node slot=%d %.32s ip=%s\n", slot, node + NODE_NAME, ipstr(nip_u32));
        memset(node_at(L.info, slot), 0, NODE_SIZE);
        uint8_t n = 0;
        for (int i = 0; i < MAX_NODES; i++)
            if (node_at(L.info, i)[NODE_CONNECTED]) n++;
        if (n == 0) n = 1;
        if (n > L.info[NI_NODE_MAX]) n = L.info[NI_NODE_MAX];
        L.info[NI_NODE_COUNT] = n;
    }
    pthread_mutex_unlock(&L.mu);
    signal_change();
}

// AP reverse path: copy the local NetworkInfo out for a room SyncNetwork/ScanResp. Under route A the local
// node IPs already live on the eden 192.168 segment, so the copy goes out byte-for-byte. Returns false when
// we are not hosting.
bool ldn_yuzu_local_ap(uint8_t *info, uint32_t size) {
    if (!info || size != NETINFO_SIZE) return false;
    pthread_mutex_lock(&L.mu);
    if (L.state != ST_AP_CREATED) { pthread_mutex_unlock(&L.mu); return false; }
    memcpy(info, L.info, NETINFO_SIZE);
    for (int k = 0; k < MAX_NODES; k++) {
        uint8_t *nd = node_at(info, k);
        if (nd[NODE_CONNECTED]) wr32(nd + NODE_IP, native_u32_to_eden(rd32(nd + NODE_IP)));
    }
    pthread_mutex_unlock(&L.mu);
    return true;
}

// ---- host
static void push_info_locked(int except) {  // to every station (and the hub server's list): the network changed
    for (int i = 1; i < MAX_NODES; i++)
        if (i != except && L.nodes[i].alive) link_send(&L.nodes[i], F_INFO, L.info, NETINFO_SIZE, NULL, 0);
    L.lobby_dirty = true;
}

// A station's connection: accepted here, or opened to the hub server for a player it announced (relay_pair != 0).
typedef struct { hsock s; struct sockaddr_in from; uint32_t relay_pair; uint64_t relay_secret; } Accepted;

static void *station_thread(void *arg) {
    Accepted acc = *(Accepted *)arg;
    free(arg);
    static __thread uint8_t buf[MAX_FRAME];
    uint8_t type;
    hset_timeout(acc.s, 5000);
    int n = frame_recv(acc.s, &type, buf);
    Hello h;
    if (n < (int)sizeof h || type != F_HELLO) { hclose(acc.s); return NULL; }
    memcpy(&h, buf, sizeof h);
    if (memcmp(h.magic, PROTO_MAGIC, 4) || h.version != PROTO_VERSION) {
        uint32_t r = R_CONNECT_REJECTED;
        frame_send(acc.s, F_REFUSE, &r, 4, NULL, 0);
        hclose(acc.s);
        return NULL;
    }
    pthread_mutex_lock(&L.mu);
    if (h.scan_only || L.state != ST_AP_CREATED) {
        uint8_t info[NETINFO_SIZE];
        memcpy(info, L.info, sizeof info);
        bool up = L.state == ST_AP_CREATED;
        pthread_mutex_unlock(&L.mu);
        if (up) frame_send(acc.s, F_INFO, info, sizeof info, NULL, 0);
        hclose(acc.s);
        return NULL;
    }
    uint32_t refuse = 0;
    int slot = 0;
    if (h.lcv < L.lcv) refuse = R_VERSION_TOO_LOW;
    else if (h.lcv > L.lcv) refuse = R_VERSION_TOO_HIGH;
    else if (L.accept_policy == 1) refuse = R_CONNECT_REJECTED;  // RejectAll
    else if (L.info[NI_NODE_COUNT] >= L.info[NI_NODE_MAX]) refuse = R_TOO_MANY_PLAYERS;
    else {
        for (slot = 1; slot < MAX_NODES && (L.nodes[slot].alive || L.nodes[slot].has_thread); slot++) {}
        if (slot >= MAX_NODES || slot >= L.info[NI_NODE_MAX]) refuse = R_TOO_MANY_PLAYERS;
    }
    if (refuse) {
        pthread_mutex_unlock(&L.mu);
        frame_send(acc.s, F_REFUSE, &refuse, 4, NULL, 0);
        hclose(acc.s);
        LOG("[ldn] refused a player%s (result %#x)\n", acc.relay_pair ? " through the hub server" : "", refuse);
        return NULL;
    }
    Link *l = &L.nodes[slot];
    l->s = acc.s, l->ip = L.subnet | (uint32_t)(slot + 1), l->alive = true, l->has_thread = true;
    l->th = pthread_self();
    l->token = arc4random() | 1, l->udp_up = false, l->udp_rx_ns = 0;
    l->relay_pair = acc.relay_pair, l->relay_secret = acc.relay_secret;
    l->uaddr = acc.from;  // (relayed: the server, whose UDP port is its TCP port)
    if (l->relay_pair && L.disc_s != BADSOCK) relay_register(L.disc_s, l);
    uint8_t *nd = node_at(L.info, slot);
    memset(nd, 0, NODE_SIZE);
    wr32(nd + NODE_IP, l->ip);
    memcpy(nd + NODE_MAC, h.mac, 6);
    nd[NODE_ID] = (uint8_t)slot;
    nd[NODE_CONNECTED] = 1;
    memcpy(nd + NODE_NAME, h.name, 0x20);
    wr16(nd + NODE_LCV, h.lcv);
    L.info[NI_NODE_COUNT]++;
    info_sane(L.info);  // keep count in step with the connected slots after adding this station
    uint8_t welcome[8 + NETINFO_SIZE] = {(uint8_t)slot};  // node, -, -, -, u32 UDP token, NetworkInfo
    wr32(welcome + 4, l->token);
    memcpy(welcome + 8, L.info, NETINFO_SIZE);
    link_send(l, F_WELCOME, welcome, sizeof welcome, NULL, 0);
    push_info_locked(slot);
    dump_netinfo("host join", L.info);
    pthread_mutex_unlock(&L.mu);
    hset_timeout(acc.s, 0);
    LOG("[ldn] %.32s joined %s as %s (node %d)\n", h.name, acc.relay_pair ? "through the hub server" : "from the LAN / by address",
        ipstr(l->ip), slot);
    signal_change();

    while ((n = frame_recv(acc.s, &type, buf)) >= 0) {
        if (type == F_PACKET && n >= (int)sizeof(VPacket)) {
            VPacket p;
            memcpy(&p, buf, sizeof p);
            p.src_ip = l->ip;  // (a station speaks for itself only)
            link_received(slot, &p, buf + sizeof p, (uint32_t)n - sizeof p);
        } else if (type == F_AUX && n > 0) {  // to the host's own game and on to the other stations
            emsync_aux_received(buf, (uint32_t)n);
            hpscale_aux_received(buf, (uint32_t)n);
            partsync_aux_received(buf, (uint32_t)n);
            for (int i = 1; i < MAX_NODES; i++)
                if (i != slot && L.nodes[i].alive) link_send(&L.nodes[i], F_AUX, buf, (uint32_t)n, NULL, 0);
        }
    }

    pthread_mutex_lock(&L.mu);
    bool was = l->alive;
    link_close(l);
    if (was && L.state == ST_AP_CREATED) {
        memset(node_at(L.info, slot), 0, NODE_SIZE);
        if (L.info[NI_NODE_COUNT] > 1) L.info[NI_NODE_COUNT]--;
        info_sane(L.info);  // recompute count from the remaining connected slots
        push_info_locked(0);
        dump_netinfo("host leave", L.info);
    }
    l->has_thread = false;
    pthread_mutex_unlock(&L.mu);
    LOG("[ldn] node %d (%s) left\n", slot, ipstr(l->ip));
    vsock_peer_gone(l->ip);
    signal_change();
    return NULL;
}

// Accepts stations and answers LAN discovery probes until the listening sockets close.
static void *host_thread(void *arg) {
    (void)arg;
    uint64_t next_register = 0;
    for (;;) {
        hsock ls = L.listen_s, ds = L.disc_s;
        if (ls == BADSOCK) break;
        uint64_t now = plat_now_ns();
        if (ds != BADSOCK && now >= next_register) {  // relayed links: until UDP from the station gets through
            next_register = now + 1000000000ull;
            for (int i = 1; i < MAX_NODES; i++)
                if (L.nodes[i].alive && L.nodes[i].relay_pair && !udp_usable(&L.nodes[i])) relay_register(ds, &L.nodes[i]);
        }
        fd_set r;
        FD_ZERO(&r);
        FD_SET(ls, &r);
        if (ds != BADSOCK) FD_SET(ds, &r);
        struct timeval tv = {0, 200000};
        int k = select((int)(ls > ds || ds == BADSOCK ? ls : ds) + 1, &r, NULL, NULL, &tv);
        if (!L.hosting) break;
        if (k <= 0) continue;
        if (FD_ISSET(ls, &r)) {
            Accepted *a = calloc(1, sizeof *a);
            socklen_t al = sizeof a->from;
            a->s = accept(ls, (struct sockaddr *)&a->from, &al);
            if (a->s == BADSOCK) { free(a); continue; }
            int one = 1;
            setsockopt(a->s, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof one);
            pthread_t t;
            if (pthread_create(&t, NULL, station_thread, a)) { hclose(a->s); free(a); }
            else pthread_detach(t);
        }
        if (ds != BADSOCK && FD_ISSET(ds, &r)) {
            static uint8_t probe[sizeof(UHdr) + sizeof(VPacket) + UDP_MAX_PAYLOAD];
            struct sockaddr_in from;
            socklen_t fl = sizeof from;
            int n = recvfrom(ds, (char *)probe, sizeof probe, 0, (struct sockaddr *)&from, &fl);
            if (n >= (int)sizeof(UHdr) && !memcmp(probe, UDP_MAGIC, 4)) {  // a station's datagram
                UHdr h;
                memcpy(&h, probe, sizeof h);
                int slot = 1;
                while (slot < MAX_NODES && !(L.nodes[slot].alive && L.nodes[slot].token == h.token)) slot++;
                if (slot == MAX_NODES) continue;
                Link *l = &L.nodes[slot];
                l->uaddr = from;  // (NAT may change it: the latest wins)
                l->udp_rx_ns = plat_now_ns();
                if (h.kind == U_HELLO) {
                    if (!l->udp_up) LOG("[ldn] node %d: game packets go by UDP\n", slot);
                    l->udp_up = true;
                    udp_send(ds, &from, l, U_HELLO_ACK, NULL, NULL, 0);
                } else if (h.kind == U_DATA && n >= (int)(sizeof h + sizeof(VPacket))) {
                    VPacket p;
                    memcpy(&p, probe + sizeof h, sizeof p);
                    p.src_ip = l->ip;
                    link_received(slot, &p, probe + sizeof h + sizeof p, (uint32_t)n - sizeof h - sizeof p);
                }
                continue;
            }
            if (n >= 6 && !memcmp(probe, PROTO_MAGIC, 4) && rd16(probe + 4) == PROTO_VERSION) {
                uint8_t reply[8 + NETINFO_SIZE];
                memcpy(reply, PROTO_MAGIC, 4);
                wr16(reply + 4, PROTO_VERSION);
                wr16(reply + 6, (uint16_t)L.port);
                pthread_mutex_lock(&L.mu);
                memcpy(reply + 8, L.info, NETINFO_SIZE);
                pthread_mutex_unlock(&L.mu);
                sendto(ds, (const char *)reply, sizeof reply, 0, (struct sockaddr *)&from, fl);
            }
        }
    }
    return NULL;
}

// ---- the hub server (internet hubs)
// ini Server: empty = the default server (LDN_DEFAULT_SERVER, config.h), "Off" = none. Its name into out
// (LOBBY_NAME bytes); false: no internet hubs. Server and Key are live settings (config_live_ldn): a change applies
// from the next search, join or connection to the server on.
#define LOBBY_NAME sizeof g_config.ldn_server
static bool lobby_server_of(const char *s, char *out) {
    if ((s[0] | 0x20) == 'o' && (s[1] | 0x20) == 'f' && (s[2] | 0x20) == 'f' && !s[3]) s = "";
    else if (!*s) s = LDN_DEFAULT_SERVER;
    snprintf(out, LOBBY_NAME, "%s", s);
    return *out;
}
static bool lobby_server(char *out) {
    char s[LOBBY_NAME];
    config_live_ldn(s, sizeof s, NULL, 0);
    return lobby_server_of(s, out);
}

// A request's header. The room is a hash of the matchmaking key (key NULL: ini Key; spaces around it ignored): hubs
// are listed only for players whose key matches, all of them without one. The server never sees the key itself.
static bool lobby_header(uint8_t *h, const char *key) {
    static const char salt[] = "MHGURecomp matchmaking key:";
    char live[sizeof g_config.ldn_key];
    if (!key) config_live_ldn(NULL, 0, live, sizeof live), key = live;
    memcpy(h, "MHGS", 4);
    wr16(h + 4, LOBBY_PROTO);
    wr16(h + 6, PROTO_VERSION);
    memset(h + 8, 0, 16);
    const char *k = key;
    while (*k == ' ') k++;
    size_t n = strlen(k);
    while (n && k[n - 1] == ' ') n--;
#ifdef __ANDROID__
    if (!n) k = "public-phone", n = strlen(k);
#endif
    if (!n) return false;
    Sha256 s;
    char hex[65];
    sha256_init(&s);
    sha256_update(&s, salt, sizeof salt - 1);
    sha256_update(&s, k, n);
    sha256_hex(&s, hex);
    for (int i = 0; i < 16; i++) {
        unsigned v;
        sscanf(hex + 2 * i, "%2x", &v);
        h[8 + i] = (uint8_t)v;
    }
    return true;
}

static const char *lobby_error(uint32_t code) {
    switch (code) {
    case SE_NOT_FOUND: return "the hub is gone";
    case SE_NO_ANSWER: return "the host did not answer";
    case SE_BUSY: return "the server is busy (too many hubs or requests from this address)";
    case SE_VERSION: return "the server speaks another protocol version";
    default: return "refused";
    }
}
static int lobby_state(uint32_t code) {  // a server's error as a HUB_* state (net.h)
    return code == SE_VERSION ? HUB_VERSION : code == SE_BUSY ? HUB_BUSY : HUB_REFUSED;
}

// What the player sees of the hub server: its last known state, for the settings menu (ldn_hub_status), and a notice
// on screen (overlay_notice) when it fails: hosting (the hub is not listed online), searching (only the LAN's hubs
// are found) or joining. Hosting notices come when the state changes; a search's every time, but not twice within
// 10 s. Texts in UI_TEXT are translated as the settings menu's (settings_locale.h,
// tests/test_settings_locale.py).
#define UI_TEXT(s) s
enum { NOTE_HOST, NOTE_SEARCH, NOTE_JOIN };
static pthread_mutex_t hub_mu = PTHREAD_MUTEX_INITIALIZER;
static struct { int state, ms, hubs; char server[LOBBY_NAME], key[sizeof g_config.ldn_key]; uint32_t check; } hub_now;
static int note_last[3];  // HUB_*: HUB_UNKNOWN and HUB_ONLINE are fine
static uint64_t note_at[3];

static void hub_set_locked(const char *srv, const char *key, int state, int ms, int hubs) {
    hub_now.state = state, hub_now.ms = ms, hub_now.hubs = hubs;
    snprintf(hub_now.server, sizeof hub_now.server, "%s", srv);
    snprintf(hub_now.key, sizeof hub_now.key, "%s", key);
}

static void hub_report(int what, const char *srv, int state, int ms, int hubs) {
    char key[sizeof g_config.ldn_key];
    config_live_ldn(NULL, 0, key, sizeof key);
    uint64_t now = plat_now_ns();
    pthread_mutex_lock(&hub_mu);
    if (hub_now.state != HUB_CHECKING && what != NOTE_JOIN) hub_set_locked(srv, key, state, ms, hubs);
    bool show = state == HUB_ONLINE ? what == NOTE_HOST && note_last[what] > HUB_ONLINE
                                    : what == NOTE_JOIN || note_last[what] != state || now - note_at[what] > 10000000000ull;
    note_last[what] = state;
    if (show) note_at[what] = now;
    pthread_mutex_unlock(&hub_mu);
    if (!show) return;
    const char *title;
    switch (state) {
    case HUB_ONLINE: title = UI_TEXT("Connected to the hub server %s"); break;
    case HUB_NOT_FOUND: title = UI_TEXT("Hub server %s not found"); break;
    case HUB_UNREACHABLE: title = UI_TEXT("Can't reach the hub server %s"); break;
    case HUB_LOST: title = UI_TEXT("Lost the connection to the hub server %s"); break;
    case HUB_BUSY: title = UI_TEXT("The hub server %s is busy"); break;
    case HUB_VERSION: title = UI_TEXT("The hub server %s runs another version"); break;
    case HUB_REFUSED: title = UI_TEXT("The hub server %s refused the request"); break;
    default: title = UI_TEXT("The hub server %s did not answer"); break;
    }
    static const char *const next[] = {UI_TEXT("Your hub is not listed online. Trying again..."),
                                       UI_TEXT("Only hubs on your local network are shown."),
                                       UI_TEXT("Could not join the hub.")};
    int lang = config_language();
    char line[LOBBY_NAME + 128];
    snprintf(line, sizeof line, settings_text(lang, title), srv);
    const char *text = state == HUB_ONLINE ? UI_TEXT("Your hub is listed online again.") : next[what];
    if (what == NOTE_SEARCH && g_config.ldn_join[0]) text = UI_TEXT("Only hubs on your local network and Join addresses are shown.");
    overlay_notice(line, settings_text(lang, text));
}

// Host: one thread per created network keeps it listed and opens a connection for each player the server announces.
// Threads of a network that is gone (lobby_gen moved on) end by themselves; nobody waits for them.
static volatile uint32_t lobby_gen;
typedef struct { uint32_t gen; struct sockaddr_in addr; uint64_t ticket; } LobbyTicket;

static bool lobby_wait(uint32_t gen, int ms) {  // false: the network is gone
    for (uint64_t end = plat_now_ns() + (uint64_t)ms * 1000000ull; plat_now_ns() < end && lobby_gen == gen;)
        plat_sleep_until_ns(plat_now_ns() + 100000000ull);
    return lobby_gen == gen;
}

static void *lobby_attach_thread(void *arg) {
    LobbyTicket t = *(LobbyTicket *)arg;
    free(arg);
    static __thread uint8_t buf[MAX_FRAME];
    hsock s = connect_to(&t.addr, 3000);
    if (s == BADSOCK) return NULL;
    uint8_t req[LOBBY_HEADER + 8], type;
    lobby_header(req, NULL);
    memcpy(req + LOBBY_HEADER, &t.ticket, 8);
    hset_timeout(s, 5000);
    int n;
    if (!frame_send(s, S_ATTACH, req, sizeof req, NULL, 0) || (n = frame_recv(s, &type, buf)) < 12 || type != S_SPLICED ||
        lobby_gen != t.gen) {
        LOG("[ldn] a player's connection through the hub server failed\n");
        hclose(s);
        return NULL;
    }
    Accepted *a = calloc(1, sizeof *a);
    a->s = s, a->from = t.addr, a->relay_pair = rd32(buf), a->relay_secret = rd64(buf + 4);
    return station_thread(a);
}

static void *lobby_thread(void *arg) {
    uint32_t gen = (uint32_t)(uintptr_t)arg;
    static __thread uint8_t buf[MAX_FRAME];
    uint8_t req[LOBBY_HEADER + NETINFO_SIZE], type;
    while (lobby_gen == gen) {
        char srv[LOBBY_NAME];
        struct sockaddr_in addr;
        hsock s = BADSOCK;
        if (!lobby_server(srv)) break;
        bool named = resolve_host(srv, LOBBY_PORT, &addr);
        if (named) s = connect_to(&addr, 3000);
        if (s == BADSOCK) {
            LOG("[ldn] hub server %s %s: this hub is not listed online (trying again in 30 s)\n", srv,
                named ? "unreachable" : "not found");
            if (lobby_gen == gen) hub_report(NOTE_HOST, srv, named ? HUB_UNREACHABLE : HUB_NOT_FOUND, -1, -1);
            if (!lobby_wait(gen, 30000)) break;
            continue;
        }
        bool keyed = lobby_header(req, NULL);
        pthread_mutex_lock(&L.mu);
        memcpy(req + LOBBY_HEADER, L.info, NETINFO_SIZE);
        L.lobby_dirty = false;
        pthread_mutex_unlock(&L.mu);
        hset_timeout(s, 5000);
        int n = -1;
        uint64_t asked = plat_now_ns();
        if (frame_send(s, S_HOST, req, sizeof req, NULL, 0)) n = frame_recv(s, &type, buf);
        if (n < 8 || type != S_HOSTED) {
            bool error = n >= 4 && type == S_ERROR;
            LOG("[ldn] hub server %s: can't list this hub (%s); trying again in 30 s\n", srv,
                error ? lobby_error(rd32(buf)) : "no answer");
            hclose(s);
            if (lobby_gen == gen) hub_report(NOTE_HOST, srv, error ? lobby_state(rd32(buf)) : HUB_NO_ANSWER, -1, -1);
            if (!lobby_wait(gen, 30000)) break;
            continue;
        }
        LOG("[ldn] hub listed on the hub server %s: %s\n", srv,
            keyed ? "players with the same matchmaking key see it" : "public, every player sees it");
        hub_report(NOTE_HOST, srv, HUB_ONLINE, (int)((plat_now_ns() - asked) / 1000000), -1);
        uint64_t now = plat_now_ns(), last_rx = now, next_ping = now + LOBBY_PING_NS;
        while (lobby_gen == gen) {
            now = plat_now_ns();
            if (L.lobby_dirty) {
                uint8_t info[NETINFO_SIZE];
                pthread_mutex_lock(&L.mu);
                memcpy(info, L.info, NETINFO_SIZE);
                L.lobby_dirty = false;
                pthread_mutex_unlock(&L.mu);
                if (!frame_send(s, S_UPDATE, info, NETINFO_SIZE, NULL, 0)) break;
            }
            if (now >= next_ping) {
                if (!frame_send(s, S_PING, NULL, 0, NULL, 0)) break;
                next_ping = now + LOBBY_PING_NS;
            }
            if (now - last_rx > 3 * LOBBY_PING_NS) break;
            fd_set r;
            FD_ZERO(&r);
            FD_SET(s, &r);
            struct timeval tv = {0, 200000};
            if (select((int)s + 1, &r, NULL, NULL, &tv) <= 0) continue;
            if ((n = frame_recv(s, &type, buf)) < 0) break;
            last_rx = plat_now_ns();
            if (type == S_INCOMING && n >= 8) {
                LobbyTicket *t = malloc(sizeof *t);
                pthread_t th;
                t->gen = gen, t->addr = addr, t->ticket = rd64(buf);
                if (pthread_create(&th, NULL, lobby_attach_thread, t)) free(t);
                else pthread_detach(th);
            }
        }
        hclose(s);
        if (lobby_gen != gen) break;
        LOG("[ldn] lost the hub server: this hub is not listed online (trying again in 10 s)\n");
        hub_report(NOTE_HOST, srv, HUB_LOST, -1, -1);
        if (!lobby_wait(gen, 10000)) break;
    }
    return NULL;
}

static void lobby_host_start(void) {
    uint32_t gen = ++lobby_gen;
    pthread_t th;
    char srv[LOBBY_NAME];
    pthread_mutex_lock(&hub_mu);
    note_last[NOTE_HOST] = HUB_ONLINE;  // (each hub tells of its own first failure)
    pthread_mutex_unlock(&hub_mu);
    if (lobby_server(srv) && !pthread_create(&th, NULL, lobby_thread, (void *)(uintptr_t)gen)) pthread_detach(th);
}
static void lobby_host_stop(void) { lobby_gen++; }

// Station: the hubs the server lists for a key (NULL: ini Key). A HUB_* state; ms: the request's round trip.
#define LOBBY_LIST_MAX 24
typedef struct {
    uint8_t infos[LOBBY_LIST_MAX][NETINFO_SIZE];
    uint64_t ids[LOBBY_LIST_MAX];
    int n, state, ms;
    struct sockaddr_in addr;
    char server[LOBBY_NAME];
} LobbyList;

static int lobby_list(const char *srv, const char *key, int connect_ms, LobbyList *r) {
    static __thread uint8_t buf[MAX_FRAME];
    r->n = 0, r->ms = -1;
    if (!resolve_host(srv, LOBBY_PORT, &r->addr)) return HUB_NOT_FOUND;
    hsock s = connect_to(&r->addr, connect_ms);
    if (s == BADSOCK) return HUB_UNREACHABLE;
    uint8_t req[LOBBY_HEADER], type;
    lobby_header(req, key);
    hset_timeout(s, 2000);
    uint64_t asked = plat_now_ns();
    int n = frame_send(s, S_LIST, req, sizeof req, NULL, 0) ? frame_recv(s, &type, buf) : -1;
    r->ms = (int)((plat_now_ns() - asked) / 1000000);
    hclose(s);
    if (n >= 4 && type == S_ERROR) return lobby_state(rd32(buf));
    if (n < 4 || type != S_HUBS) return HUB_NO_ANSWER;
    uint32_t count = rd32(buf);
    for (uint32_t i = 0; i < count && r->n < LOBBY_LIST_MAX && 4 + (i + 1) * (8 + NETINFO_SIZE) <= (uint32_t)n; i++) {
        const uint8_t *e = buf + 4 + i * (8 + NETINFO_SIZE);
        r->ids[r->n] = rd64(e);
        memcpy(r->infos[r->n++], e + 8, NETINFO_SIZE);
    }
    return HUB_ONLINE;
}

static void *lobby_list_thread(void *arg) {  // (while the LAN is searched; r->server set)
    LobbyList *r = arg;
    static int last = HUB_ONLINE;
    r->state = lobby_list(r->server, NULL, 1500, r);
    if (r->state != last && r->state != HUB_ONLINE)
        LOG("[ldn] hub server %s: %s: only LAN / Join hubs are searched\n", r->server,
            r->state == HUB_NOT_FOUND ? "not found" : r->state == HUB_UNREACHABLE ? "unreachable" : "no list");
    last = r->state;
    hub_report(NOTE_SEARCH, r->server, r->state, r->ms, r->state == HUB_ONLINE ? r->n : -1);
    return NULL;
}

// The settings menu's check (net.h): the server and key being edited, in a thread of its own.
typedef struct { uint32_t check; char server[LOBBY_NAME], key[sizeof g_config.ldn_key]; } HubCheck;

static void *hub_check_thread(void *arg) {
    HubCheck *c = arg;
    LobbyList *r = malloc(sizeof *r);
    int state = r ? lobby_list(c->server, c->key, 3000, r) : HUB_UNKNOWN;
    int ms = r ? r->ms : -1, hubs = state == HUB_ONLINE ? r->n : -1;
    pthread_mutex_lock(&hub_mu);
    if (hub_now.check == c->check) hub_set_locked(c->server, c->key, state, ms, hubs);
    pthread_mutex_unlock(&hub_mu);
    LOG("[ldn] hub server check: %s: state %d, %d ms, %d hub(s) for this key\n", c->server, state, ms, hubs);
    free(r);
    free(c);
    return NULL;
}

void ldn_hub_check(const char *server, const char *key) {
    HubCheck *c = calloc(1, sizeof *c);
    pthread_t th;
    if (!c) return;
    hnet_init();
    bool on = lobby_server_of(server, c->server);
    snprintf(c->key, sizeof c->key, "%s", key);
    pthread_mutex_lock(&hub_mu);
    c->check = ++hub_now.check;
    hub_set_locked(c->server, c->key, on ? HUB_CHECKING : HUB_OFF, -1, -1);
    pthread_mutex_unlock(&hub_mu);
    if (on && !pthread_create(&th, NULL, hub_check_thread, c)) {
        pthread_detach(th);
        return;
    }
    if (on) {
        pthread_mutex_lock(&hub_mu);
        hub_set_locked(c->server, c->key, HUB_UNKNOWN, -1, -1);
        pthread_mutex_unlock(&hub_mu);
    }
    free(c);
}

int ldn_hub_status(const char *server, const char *key, int *ms, int *hubs) {
    char name[LOBBY_NAME];
    if (!lobby_server_of(server, name)) return HUB_OFF;
    pthread_mutex_lock(&hub_mu);
    // (the server's state holds whatever the key; the hub count only for the key it was for)
    int state = strcmp(hub_now.server, name) ? HUB_UNKNOWN : hub_now.state;
    if (ms) *ms = hub_now.ms;
    if (hubs) *hubs = strcmp(hub_now.key, key) ? -1 : hub_now.hubs;
    pthread_mutex_unlock(&hub_mu);
    return state;
}

// ---- public-room browser cache (settings menu): a cached copy of the last hub-server LIST
static LobbyList browse;
static pthread_mutex_t browse_mu = PTHREAD_MUTEX_INITIALIZER;
static int browse_state = HUB_UNKNOWN;

typedef struct { char server[LOBBY_NAME], key[sizeof g_config.ldn_key]; } BrowseReq;

static void *browse_thread(void *arg) {
    BrowseReq *r = arg;
    LobbyList *tmp = calloc(1, sizeof *tmp);
    int state = tmp ? lobby_list(r->server, r->key, 2500, tmp) : HUB_UNKNOWN;
    pthread_mutex_lock(&browse_mu);
    if (tmp) {
        browse.n = tmp->n, browse.state = state, browse.ms = tmp->ms;
        for (int i = 0; i < tmp->n; i++) {
            browse.ids[i] = tmp->ids[i];
            memcpy(browse.infos[i], tmp->infos[i], NETINFO_SIZE);
        }
    }
    browse_state = state;
    pthread_mutex_unlock(&browse_mu);
    free(tmp);
    free(r);
    return NULL;
}

void ldn_browse_refresh(const char *server, const char *key) {
    BrowseReq *r = calloc(1, sizeof *r);
    if (!r) return;
    hnet_init();
    lobby_server_of(server, r->server);
    snprintf(r->key, sizeof r->key, "%s", key ? key : "");
    pthread_t th;
    if (!pthread_create(&th, NULL, browse_thread, r)) { pthread_detach(th); return; }
    free(r);
}

int ldn_browse_state(void) {
    pthread_mutex_lock(&browse_mu);
    int s = browse_state;
    pthread_mutex_unlock(&browse_mu);
    return s;
}

int ldn_browse_count(void) {
    pthread_mutex_lock(&browse_mu);
    int n = browse.n;
    pthread_mutex_unlock(&browse_mu);
    return n;
}

bool ldn_browse_entry(int i, LdnBrowseEntry *out) {
    if (!out) return false;
    pthread_mutex_lock(&browse_mu);
    if (i < 0 || i >= browse.n) { pthread_mutex_unlock(&browse_mu); return false; }
    const uint8_t *info = browse.infos[i];
    memset(out, 0, sizeof *out);
    uint8_t slen = info[NI_SSID];
    if (slen > 32) slen = 32;
    memcpy(out->ssid, info + NI_SSID + 1, slen);
    out->ssid[slen] = 0;
    out->count = info[NI_NODE_COUNT], out->max = info[NI_NODE_MAX];
    out->hub = browse.ids[i];
    memcpy(out->bssid, info + NI_BSSID, 6);
    memcpy(out->session, info + NI_SESSION_ID, 16);
    pthread_mutex_unlock(&browse_mu);
    return true;
}

// Joining a listed hub: the server asks its host to connect and splices the two. 0, else an nn::ldn result.
static uint32_t lobby_join(const struct sockaddr_in *addr, uint64_t hub, hsock *out, uint32_t *pair, uint64_t *secret) {
    static uint8_t buf[MAX_FRAME];
    char srv[LOBBY_NAME];
    if (!lobby_server(srv)) snprintf(srv, sizeof srv, "%s", inet_ntoa(addr->sin_addr));
    hsock s = connect_to(addr, 3000);
    if (s == BADSOCK) {
        LOG("[ldn] can't reach the hub server\n");
        hub_report(NOTE_JOIN, srv, HUB_UNREACHABLE, -1, -1);
        return R_CONNECT_TIMEOUT;
    }
    uint8_t req[LOBBY_HEADER + 8], type;
    lobby_header(req, NULL);
    memcpy(req + LOBBY_HEADER, &hub, 8);
    hset_timeout(s, 12000);  // (the server waits up to 10 s for the host)
    int n = frame_send(s, S_JOIN, req, sizeof req, NULL, 0) ? frame_recv(s, &type, buf) : -1;
    if (n >= 12 && type == S_SPLICED) {
        *out = s, *pair = rd32(buf), *secret = rd64(buf + 4);
        return 0;
    }
    hclose(s);
    uint32_t code = n >= 4 && type == S_ERROR ? rd32(buf) : 0;
    LOG("[ldn] joining through the hub server failed: %s\n", code ? lobby_error(code) : "no answer");
    if (code == SE_NO_ANSWER) {  // (a hub that is gone: the game says so itself)
        int lang = config_language();
        overlay_notice(settings_text(lang, UI_TEXT("Could not join the hub.")),
                       settings_text(lang, UI_TEXT("The host did not answer through the hub server.")));
    } else if (code != SE_NOT_FOUND) {
        hub_report(NOTE_JOIN, srv, code ? lobby_state(code) : HUB_NO_ANSWER, -1, -1);
    }
    return code == SE_NOT_FOUND ? R_CONNECT_NOT_FOUND : code == SE_BUSY ? R_CONNECT_REJECTED : R_CONNECT_TIMEOUT;
}

static bool host_start(void) {
    hnet_init();
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)g_config.ldn_port);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    hsock ls = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    bool bound = ls != BADSOCK && !bind(ls, (struct sockaddr *)&a, sizeof a);
    bool any_port = false;  // the port is taken: still hosting through the hub server, on a port of the system's choice
    char srv[LOBBY_NAME];
    bool online = lobby_server(srv);
    if (ls != BADSOCK && !bound && online) {
        a.sin_port = 0;
        any_port = bound = !bind(ls, (struct sockaddr *)&a, sizeof a);
    }
    if (!bound || listen(ls, 8)) {
        LOG("[ldn] can't listen on TCP port %d (in use by another program?): nobody can join this hub\n", g_config.ldn_port);
        if (ls != BADSOCK) hclose(ls);
        return false;
    }
    hsock ds = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (ds != BADSOCK && bind(ds, (struct sockaddr *)&a, sizeof a)) {
        a.sin_port = 0;  // (for the hub server's relay; LAN search needs the port)
        if (!online || bind(ds, (struct sockaddr *)&a, sizeof a)) { hclose(ds); ds = BADSOCK; }
        if (!any_port) LOG("[ldn] UDP port %d is in use: no LAN search (only Join addresses)\n", g_config.ldn_port);
    }
    L.listen_s = ls, L.disc_s = ds, L.hosting = true, L.port = g_config.ldn_port;
    pthread_create(&L.host_th, NULL, host_thread, NULL);
    if (any_port) LOG("[ldn] port %d is in use: hosting only through the hub server\n", g_config.ldn_port);
    else LOG("[ldn] hosting: players join this computer's address, port %d (TCP, and UDP for LAN search and game packets)\n",
             g_config.ldn_port);
    // #117 gating: once joined through the yuzu/eden ENet room, do not register this AP on the native Go
    // hub server (that link is unreachable in practice and only logs unreachable warnings + idles a thread).
    // A plain native/LAN host (not in a yuzu room) still registers as before.
    if (!yuzu_active() && !yuzu_hosting()) lobby_host_start();
    return true;
}

static void host_stop(uint32_t reason) {  // (caller: not holding L.mu)
    lobby_host_stop();
    if (L.hosting) {
        L.hosting = false;
        pthread_join(L.host_th, NULL);
        hclose(L.listen_s);
        if (L.disc_s != BADSOCK) hclose(L.disc_s);
        L.listen_s = L.disc_s = BADSOCK;
    }
    for (int i = 1; i < MAX_NODES; i++) {
        Link *l = &L.nodes[i];
        if (l->alive) link_send(l, F_DESTROY, &reason, 4, NULL, 0);
        link_close(l);
    }
    for (int i = 1; i < MAX_NODES; i++)  // (their threads see the closed sockets and end)
        for (int t = 0; t < 200 && L.nodes[i].has_thread; t++) plat_sleep_until_ns(plat_now_ns() + 5000000);
}

// ---- station
static void *uplink_thread(void *arg) {
    (void)arg;
    static __thread uint8_t buf[MAX_FRAME];
    uint8_t type;
    int n, reason = DR_SIGNAL_LOST;
    while ((n = frame_recv(L.up.s, &type, buf)) >= 0) {
        if (type == F_PACKET && n >= (int)sizeof(VPacket)) {
            VPacket p;
            memcpy(&p, buf, sizeof p);
            link_received(0, &p, buf + sizeof p, (uint32_t)n - sizeof p);
        } else if (type == F_INFO && n >= NETINFO_SIZE && info_sane(buf)) {
            pthread_mutex_lock(&L.mu);
            memcpy(L.info, buf, NETINFO_SIZE);
            pthread_mutex_unlock(&L.mu);
            signal_change();
        } else if (type == F_DESTROY && n >= 4) {
            reason = (int)rd32(buf);
        } else if (type == F_AUX && n > 0) {
            emsync_aux_received(buf, (uint32_t)n);
            hpscale_aux_received(buf, (uint32_t)n);
            partsync_aux_received(buf, (uint32_t)n);
        }
    }
    L.uth_run = false;
    pthread_mutex_lock(&L.mu);
    bool lost = L.up.alive;  // (else: we disconnected ourselves)
    link_close(&L.up);
    if (lost && L.state == ST_STATION_CONNECTED) {
        L.state = ST_ERROR, L.reason = reason;
        LOG("[ldn] connection to the host ended (reason %d)\n", reason);
    }
    pthread_mutex_unlock(&L.mu);
    if (lost) { vsock_network_down(); signal_change(); }
    return NULL;
}

// The station's datagrams: hello (every 2 s once answered, else every 0.5 s) and the host's packets.
static void *station_udp_thread(void *arg) {
    (void)arg;
    static __thread uint8_t buf[sizeof(UHdr) + sizeof(VPacket) + UDP_MAX_PAYLOAD];
    hsock us = L.us;
    uint64_t next_hello = 0;
    hset_timeout(us, 250);
    while (L.uth_run) {
        uint64_t now = plat_now_ns();
        if (now >= next_hello) {
            udp_send(us, NULL, &L.up, U_HELLO, NULL, NULL, 0);
            next_hello = now + (L.up.udp_up ? 2000000000ull : 500000000ull);
        }
        int n = recv(us, (char *)buf, sizeof buf, 0);
        if (n < 0) { plat_sleep_until_ns(plat_now_ns() + 20000000); continue; }  // (timeout, or ICMP unreachable)
        UHdr h;
        if (n < (int)sizeof h || memcmp(buf, UDP_MAGIC, 4)) continue;
        memcpy(&h, buf, sizeof h);
        if (h.token != L.up.token) continue;
        L.up.udp_rx_ns = plat_now_ns();
        if (h.kind == U_HELLO_ACK && !L.up.udp_up) {
            L.up.udp_up = true;
            LOG("[ldn] UDP to the host works: game packets go by UDP\n");
        } else if (h.kind == U_DATA && n >= (int)(sizeof h + sizeof(VPacket))) {
            VPacket p;
            memcpy(&p, buf + sizeof h, sizeof p);
            link_received(0, &p, buf + sizeof h + sizeof p, (uint32_t)n - sizeof h - sizeof p);
        }
        if (L.up.udp_up && plat_now_ns() - L.up.udp_rx_ns > UDP_SILENCE_NS) {
            L.up.udp_up = false;
            LOG("[ldn] nothing by UDP from the host for 15 s: game packets go by TCP\n");
        }
    }
    return NULL;
}

static void station_leave(void) {  // (caller: not holding L.mu)
    // A: announce our own departure to the host before tearing the local station down, so the host drops our
    // ghost slot instead of keeping it until the next SyncNetwork. Built under L.mu, sent after unlock.
    uint8_t leave_blob[YUZU_NODEINFO_SIZE];
    uint8_t leave_host[4] = {0};
    bool send_leave = false;
    pthread_mutex_lock(&L.mu);
    if ((L.state == ST_STATION_CONNECTED || L.state == ST_ERROR) && L.own_ip) {
        memset(leave_blob, 0, sizeof leave_blob);
        wr32(leave_blob + NODE_IP, native_u32_to_eden(L.own_ip));
        memcpy(leave_blob + NODE_MAC, L.own_mac, 6);
        leave_blob[NODE_ID] = (uint8_t)L.own_slot;
        leave_blob[NODE_CONNECTED] = 1;
        memcpy(leave_blob + NODE_NAME, L.own_name, 0x20);
        wr16(leave_blob + NODE_LCV, L.own_lcv);
        memcpy(leave_host, L.own_yhost, 4);
        send_leave = true;
    }
    pthread_mutex_unlock(&L.mu);
    if (send_leave) {
        yuzu_send_disconnect(leave_host, leave_blob);
        LOG("[ldn] station leave: sent LdnDisconnect to host\n");
    }
    if (L.up.has_thread) {
        link_close(&L.up);
        pthread_join(L.up.th, NULL);
        L.up.has_thread = false;
    }
    if (L.us != BADSOCK) {
        L.uth_run = false;
        pthread_join(L.uth, NULL);
        hclose(L.us);
        L.us = BADSOCK;
    }
    L.up.udp_up = false;
    vsock_network_down();
}

#ifdef __ANDROID__
#include <SDL3/SDL.h>
#include <ifaddrs.h>
#include <jni.h>
#include <net/if.h>
// Android's Wi-Fi drops broadcasts to save battery unless an app asks otherwise: on while the local play service is up
// (GameActivity.lanSearch)
static void lan_wifi(bool on) {
    JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
    jobject act = env ? (jobject)SDL_GetAndroidActivity() : NULL;
    if (!act) return;
    jclass cls = (*env)->GetObjectClass(env, act);
    jmethodID m = cls ? (*env)->GetStaticMethodID(env, cls, "lanSearch", "(Z)V") : NULL;
    if (m) (*env)->CallStaticVoidMethod(env, cls, m, (jboolean)on);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    if (cls) (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, act);
}
// The probe to each network's own broadcast address as well: 255.255.255.255 follows the default route, and on a phone
// that can be mobile data, or nothing when it is the Wi-Fi hotspot
static void probe_networks(hsock u, const uint8_t *probe, size_t size, struct sockaddr_in to) {
    struct ifaddrs *all = NULL;
    if (getifaddrs(&all)) return;
    int sent = 0;
    for (struct ifaddrs *i = all; i; i = i->ifa_next) {
        if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET || !(i->ifa_flags & IFF_BROADCAST) || !(i->ifa_flags & IFF_UP) ||
            !i->ifa_broadaddr)
            continue;
        to.sin_addr = ((struct sockaddr_in *)(void *)i->ifa_broadaddr)->sin_addr;
        sendto(u, (const char *)probe, size, 0, (struct sockaddr *)&to, sizeof to);
        ONCE("[ldn] searching on %s (%s)\n", i->ifa_name, inet_ntoa(to.sin_addr));
        sent++;
    }
    freeifaddrs(all);
    ONCE("[ldn] %d local network(s) to search\n", sent);
}
#else
static void lan_wifi(bool on) { (void)on; }
#endif

// Hosts to ask: ini Join (comma separated host[:port]) and this computer.
static int scan_addresses(struct sockaddr_in *out, int max) {
    int n = 0;
    char list[sizeof g_config.ldn_join];
    snprintf(list, sizeof list, "%s", g_config.ldn_join);
    for (char *t = strtok(list, ", ;"); t && n < max; t = strtok(NULL, ", ;")) {
        if (resolve_host(t, g_config.ldn_port, &out[n])) n++;
        else LOG("[ldn] Join address \"%s\" not found\n", t);
    }
    return n;
}

#define SEARCH_NS 1500000000ull      // how long a LAN search listens
#define SEARCH_ASK_NS 500000000ull   // and how often it asks
// Collects the networks of hosts that answer: by address (TCP) and by LAN broadcast (UDP).
static int discover(uint8_t (*infos)[NETINFO_SIZE], struct sockaddr_in *addrs, int max) {
    hnet_init();
    int n = 0;
    static __thread uint8_t buf[MAX_FRAME];
    struct sockaddr_in targets[8];
    int nt = scan_addresses(targets, 8);
    Hello h = make_hello(true, NULL);
    for (int i = 0; i < nt && n < max; i++) {
        hsock s = connect_to(&targets[i], 1500);
        if (s == BADSOCK) continue;
        hset_timeout(s, 1500);
        uint8_t type;
        int k;
        if (frame_send(s, F_HELLO, &h, sizeof h, NULL, 0) && (k = frame_recv(s, &type, buf)) >= NETINFO_SIZE && type == F_INFO) {
            memcpy(infos[n], buf, NETINFO_SIZE);
            addrs[n++] = targets[i];
        }
        hclose(s);
    }
    hsock u = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (u == BADSOCK) return n;
    int one = 1;
    setsockopt(u, SOL_SOCKET, SO_BROADCAST, (const char *)&one, sizeof one);
    uint8_t probe[8];
    memcpy(probe, PROTO_MAGIC, 4);
    wr16(probe + 4, PROTO_VERSION);
    wr16(probe + 6, 0);
    struct sockaddr_in to = {0};
    to.sin_family = AF_INET;
    to.sin_port = htons((uint16_t)g_config.ldn_port);
    // Asked more than once, and given time: on Wi-Fi a broadcast waits at the router for the next beacon that wakes a
    // device saving power (a phone's reply took longer than the 400 ms this used to wait)
    uint64_t next_ask = 0, end = plat_now_ns() + SEARCH_NS;
    for (uint64_t now; (now = plat_now_ns()) < end && n < max;) {
        if (now >= next_ask) {
            next_ask = now + SEARCH_ASK_NS;
            to.sin_addr.s_addr = htonl(INADDR_BROADCAST);
            sendto(u, (const char *)probe, sizeof probe, 0, (struct sockaddr *)&to, sizeof to);
#ifdef __ANDROID__
            probe_networks(u, probe, sizeof probe, to);
#endif
            to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            sendto(u, (const char *)probe, sizeof probe, 0, (struct sockaddr *)&to, sizeof to);
        }
        fd_set r;
        FD_ZERO(&r);
        FD_SET(u, &r);
        uint64_t left = ((next_ask < end ? next_ask : end) - now) / 1000;
        struct timeval tv = {(long)(left / 1000000), (long)(left % 1000000)};
        if (select((int)u + 1, &r, NULL, NULL, &tv) <= 0) continue;
        struct sockaddr_in from;
        socklen_t fl = sizeof from;
        int k = recvfrom(u, (char *)buf, MAX_FRAME, 0, (struct sockaddr *)&from, &fl);
        if (k < 8 + NETINFO_SIZE || memcmp(buf, PROTO_MAGIC, 4) || rd16(buf + 4) != PROTO_VERSION) continue;
        bool dup = false;
        for (int i = 0; i < n; i++) dup |= !memcmp(infos[i] + NI_BSSID, buf + 8 + NI_BSSID, 6);
        if (dup) continue;
        memcpy(infos[n], buf + 8, NETINFO_SIZE);
        from.sin_port = htons(rd16(buf + 6));
        addrs[n++] = from;
    }
    hclose(u);
    return n;
}

// ---- nn::ldn

HLE_FUNC("_ZN2nn3ldn10InitializeEv", a_ldn_initialize) { NTRACE();
    lan_wifi(true);
    pthread_mutex_lock(&L.mu);
    if (!L.ev) L.ev = kernel_create_event_pair(&(uint32_t){0}, &L.ev_r);
    LOG("[ldn] initialize enter state=%d\n", L.state);
    if (L.state == ST_NONE) {
        L.state = ST_INITIALIZED, L.reason = DR_NONE;
        rand_bytes(L.mac, 6);
        L.mac[0] = (uint8_t)((L.mac[0] & 0xFC) | 0x02);  // locally administered, unicast
    }
    LOG("[ldn] initialize -> state=%d\n", L.state);
    pthread_mutex_unlock(&L.mu);
    ONCE("[ldn] local play over IP: host port %d, join %s (state event %x)\n", g_config.ldn_port,
         g_config.ldn_join[0] ? g_config.ldn_join : "(LAN search only)", L.ev_r);
    RET(0);
}

static void to_initialized(void) {
    if (cheats_paused570()) cheats_pause570(false);
    int st = L.state;
    if (st > ST_INITIALIZED) __atomic_store_n(&g_pause_net_left_ns, plat_now_ns(), __ATOMIC_RELEASE);
    LOG("[ldn] to_initialized: from state=%d\n", st);
    if (st == ST_AP_CREATED || st == ST_ACCESS_POINT) host_stop(DR_DESTROYED_BY_USER);
    if (st == ST_STATION_CONNECTED || st == ST_STATION || st == ST_ERROR) station_leave();
    if (st == ST_AP_CREATED) vsock_network_down();
    L.own_ip = L.subnet = 0;
    L.own_slot = 0;
    memset(L.own_mac, 0, 6);
    memset(L.own_name, 0, 0x20);
    L.own_lcv = 0;
    memset(L.own_yhost, 0, 4);
    // Drop cached remote AP snapshots on any leave path so a re-scan does not list stale ghost networks.
    yuzu_nets_clear();
    yuzu_probe_reset();
}

HLE_FUNC("_ZN2nn3ldn8FinalizeEv", a_ldn_finalize) { NTRACE();
    LOG("[ldn] Finalize: from state=%d\n", L.state);
    lan_wifi(false);
    to_initialized();
    L.state = ST_NONE;
    (void)c;
}
HLE_FUNC("_ZN2nn3ldn8GetStateEv", a_ldn_get_state) { NTRACE(); RET(L.state); }
HLE_FUNC("_ZN2nn3ldn19GetDisconnectReasonEv", a_ldn_get_reason) { NTRACE(); RET(L.reason); }

// AttachStateChangeEvent(SystemEventType *): the event fires on every change of the state or the network
HLE_FUNC("_ZN2nn3ldn22AttachStateChangeEventEPNS_2os15SystemEventTypeE", a_ldn_attach_event) { NTRACE();
    if (!L.ev) L.ev = kernel_create_event_pair(&(uint32_t){0}, &L.ev_r);
    c->r[1] = L.ev_r;
    c->r[2] = 0;  // not managed: the handle stays ours
    c->r[3] = 1;  // auto clear
    guest_call(c, guest_sym("_ZN2nn2os33AttachReadableHandleToSystemEventEPNS0_15SystemEventTypeEjbNS0_14EventClearModeE"));
}

HLE_FUNC("_ZN2nn3ldn14GetNetworkInfoEPNS0_11NetworkInfoE", a_ldn_get_network_info) { NTRACE();
    if (!ldn_net_up()) { RET(R_INVALID_STATE); return; }
    pthread_mutex_lock(&L.mu);
    memcpy(ARGP(0), L.info, NETINFO_SIZE);
    pthread_mutex_unlock(&L.mu);
    RET(0);
}

HLE_FUNC("_ZN2nn3ldn14GetIpv4AddressEPNS0_11Ipv4AddressEPNS0_10SubnetMaskE", a_ldn_get_ipv4) { NTRACE();
    if (!ldn_net_up()) { RET(R_INVALID_STATE); return; }
    if (ARG(0)) ST32(ARG(0), L.own_ip);
    if (ARG(1)) ST32(ARG(1), 0xFFFFFF00u);
    RET(0);
}

HLE_FUNC("_ZN2nn3ldn20GetSecurityParameterEPNS0_17SecurityParameterE", a_ldn_get_sec_param) { NTRACE();
    if (!ldn_net_up()) { RET(R_INVALID_STATE); return; }
    memcpy(ARGP(0), L.info + NI_SEC_PARAM, 0x10);
    memcpy((uint8_t *)ARGP(0) + 0x10, L.info + NI_SESSION_ID, 0x10);
    RET(0);
}

HLE_FUNC("_ZN2nn3ldn16GetNetworkConfigEPNS0_13NetworkConfigE", a_ldn_get_net_config) { NTRACE();
    if (!ldn_net_up()) { RET(R_INVALID_STATE); return; }
    uint8_t *o = ARGP(0);
    memset(o, 0, 0x20);
    memcpy(o, L.info, 0x10);  // IntentId
    wr16(o + 0x10, rd16(L.info + NI_CHANNEL));
    o[0x12] = L.info[NI_NODE_MAX];
    wr16(o + 0x14, L.lcv);
    RET(0);
}

// ---- access point (host)
HLE_FUNC("_ZN2nn3ldn15OpenAccessPointEv", a_ldn_open_ap) { NTRACE();
    LOG("[ldn] open_ap enter state=%d\n", L.state);
    if (L.state != ST_INITIALIZED) { LOG("[ldn] open_ap FAIL: state=%d != INITIALIZED(1) -> R_INVALID_STATE\n", L.state); RET(R_INVALID_STATE); return; }
    L.state = ST_ACCESS_POINT;
    LOG("[ldn] open_ap OK -> ACCESS_POINT(2)\n");
    signal_change();
    RET(0);
}
HLE_FUNC("_ZN2nn3ldn16CloseAccessPointEv", a_ldn_close_ap) { NTRACE();
    if (L.state != ST_ACCESS_POINT && L.state != ST_AP_CREATED) { RET(R_INVALID_STATE); return; }
    to_initialized();
    L.state = ST_INITIALIZED;
    signal_change();
    RET(0);
}

static uint32_t create_network(const uint8_t *cfg, const uint8_t *sec, const uint8_t *sec_param, const uint8_t *user) {
    LOG("[ldn] create_network enter state=%d\n", L.state);
    if (L.state != ST_ACCESS_POINT) { LOG("[ldn] create_network FAIL: state=%d != ACCESS_POINT(2) -> R_INVALID_STATE\n", L.state); return R_INVALID_STATE; }
    // Read the room backend state outside L.mu (yuzu_my_ip takes Y.mu; avoid locking L.mu -> Y.mu nested).
    bool be_active = yuzu_active();
    bool be_hosting = yuzu_hosting();
    uint8_t myb[4] = {0};
    if (be_active) yuzu_my_ip(myb);
    LOG("[ldn] create_network backend: active=%d hosting=%d myb=%d.%d.%d.%d\n", be_active, be_hosting, myb[0], myb[1], myb[2], myb[3]);
    pthread_mutex_lock(&L.mu);
    LOG("[ldn] create_network L.mu locked\n");
    memset(L.info, 0, NETINFO_SIZE);
    memcpy(L.info, cfg, 0x10);  // IntentId
    if (sec_param) {
        memcpy(L.info + NI_SEC_PARAM, sec_param, 0x10);
        memcpy(L.info + NI_SESSION_ID, sec_param + 0x10, 0x10);
    } else {
        rand_bytes(L.info + NI_SEC_PARAM, 0x10);
        rand_bytes(L.info + NI_SESSION_ID, 0x10);
    }
    memcpy(L.info + NI_BSSID, L.mac, 6);
    char ssid[33];
    snprintf(ssid, sizeof ssid, "MHGURecomp%08x%08x", arc4random(), arc4random());
    L.info[NI_SSID] = (uint8_t)strlen(ssid);
    memcpy(L.info + NI_SSID + 1, ssid, strlen(ssid));
    uint16_t ch = rd16(cfg + 0x10);
    wr16(L.info + NI_CHANNEL, ch ? ch : 6);
    L.info[NI_LINK_LEVEL] = 3;
    L.info[NI_NETWORK_TYPE] = 2;  // ldn
    wr16(L.info + NI_SEC_MODE, rd16(sec));
    L.info[NI_ACCEPT_POLICY] = (uint8_t)L.accept_policy;
    uint8_t max = cfg[0x12];
    L.info[NI_NODE_MAX] = max >= 1 && max <= MAX_NODES ? max : MAX_NODES;
    L.info[NI_NODE_COUNT] = 1;
    L.lcv = rd16(cfg + 0x14);
    // Align the host's own fake IP with the room backend so the AP snapshot's nodes[0] IP matches the member's
    // room-assigned fake IP: an eden station sends Connect to nodes[0].ip and the relay room routes that packet
    // by fake_ip. A random 192.168.x.1 would not match the member table, so Connect/ProxyPacket would be dropped
    // as unknown IP. Station-side already adopted yuzu_my_ip(); this mirrors that on the host side.
    if (be_active && myb[0] && myb[1]) {
        L.own_ip = (uint32_t)myb[0] << 24 | (uint32_t)myb[1] << 16 | (uint32_t)myb[2] << 8 | myb[3];
        L.subnet = L.own_ip & 0xFFFFFF00u;
    } else if (be_hosting) {
        L.own_ip = 0xC0A80001u;  // 192.168.0.1 host self, matches broadcast_room_information
        L.subnet = 0xC0A80000u;
    } else {
        L.subnet = 0xC0A80000u | (uint32_t)(1 + arc4random() % 254) << 8;  // 192.168.x.0/24 local LAN fallback
        L.own_ip = L.subnet | 1;
    }
    uint8_t *nd = node_at(L.info, 0);
    wr32(nd + NODE_IP, L.own_ip);
    memcpy(nd + NODE_MAC, L.mac, 6);
    nd[NODE_ID] = 0;
    nd[NODE_CONNECTED] = 1;
    memcpy(nd + NODE_NAME, user, 0x20);
    wr16(nd + NODE_LCV, L.lcv);
    wr16(L.info + NI_ADV_SIZE, (uint16_t)L.adv_size);
    memcpy(L.info + NI_ADV, L.adv, L.adv_size);
    uint64_t auth = ((uint64_t)arc4random() << 32) | arc4random();
    memcpy(L.info + NI_AUTH_ID, &auth, 8);
    memset(L.nodes, 0, sizeof L.nodes);
    for (int i = 0; i < MAX_NODES; i++) pthread_mutex_init(&L.nodes[i].wmu, NULL);
    pthread_mutex_unlock(&L.mu);
    LOG("[ldn] create_network info filled, calling host_start\n");
    host_start();
    LOG("[ldn] create_network host_start returned\n");
    L.state = ST_AP_CREATED;
    LOG("[ldn] network created: %s, up to %d players, version %u (ip-src=%s)\n",
        ipstr(L.own_ip), L.info[NI_NODE_MAX], L.lcv,
        yuzu_active() ? "room-myip" : yuzu_hosting() ? "host-server" : "local-lan");
    dump_netinfo("local AP", L.info);
    signal_change();
    return 0;
}

// CreateNetwork(const NetworkConfig &, const SecurityConfig &, const UserConfig &)
HLE_FUNC("_ZN2nn3ldn13CreateNetworkERKNS0_13NetworkConfigERKNS0_14SecurityConfigERKNS0_10UserConfigE", a_ldn_create) { NTRACE();
    RET(create_network(ARGP(0), ARGP(1), NULL, ARGP(2)));
}
// CreateNetworkPrivate(config, security, SecurityParameter, user, address entry count, const AddressEntry *)
HLE_FUNC("_ZN2nn3ldn20CreateNetworkPrivateERKNS0_13NetworkConfigERKNS0_14SecurityConfigERKNS0_17SecurityParameterERKNS0_10UserConfigEiPKNS0_12AddressEntryE",
         a_ldn_create_private) {
    RET(create_network(ARGP(0), ARGP(1), ARGP(2), ARGP(3)));
}

HLE_FUNC("_ZN2nn3ldn14DestroyNetworkEv", a_ldn_destroy) { NTRACE();
    if (L.state != ST_AP_CREATED) { RET(R_INVALID_STATE); return; }
    host_stop(DR_DESTROYED_BY_USER);
    vsock_network_down();
    L.state = ST_ACCESS_POINT;
    L.own_ip = L.subnet = 0;
    yuzu_nets_clear();
    yuzu_probe_reset();
    LOG("[ldn] network destroyed\n");
    signal_change();
    RET(0);
}

HLE_FUNC("_ZN2nn3ldn16SetAdvertiseDataEPKvj", a_ldn_set_advertise) { NTRACE();
    uint32_t n = ARG(1) < ADV_MAX ? ARG(1) : ADV_MAX;
    pthread_mutex_lock(&L.mu);
    memcpy(L.adv, ARGP(0), n);
    L.adv_size = n;
    if (L.state == ST_AP_CREATED) {
        wr16(L.info + NI_ADV_SIZE, (uint16_t)n);
        memset(L.info + NI_ADV, 0, ADV_MAX);
        memcpy(L.info + NI_ADV, L.adv, n);
        push_info_locked(0);
    }
    pthread_mutex_unlock(&L.mu);
    RET(0);
}

HLE_FUNC("_ZN2nn3ldn22SetStationAcceptPolicyENS0_12AcceptPolicyE", a_ldn_set_accept) { NTRACE();
    pthread_mutex_lock(&L.mu);
    L.accept_policy = (int)ARG(0);
    if (L.state == ST_AP_CREATED) { L.info[NI_ACCEPT_POLICY] = (uint8_t)ARG(0); push_info_locked(0); }
    pthread_mutex_unlock(&L.mu);
    RET(0);
}

// Reject(Ipv4Address): the host sends a player away
HLE_FUNC("_ZN2nn3ldn6RejectENS0_11Ipv4AddressE", a_ldn_reject) { NTRACE();
    uint32_t r = DR_REJECTED;
    for (int i = 1; i < MAX_NODES; i++)
        if (L.nodes[i].alive && L.nodes[i].ip == ARG(0)) {
            link_send(&L.nodes[i], F_DESTROY, &r, 4, NULL, 0);
            link_close(&L.nodes[i]);
        }
    RET(0);
}

// ---- station (joining)
HLE_FUNC("_ZN2nn3ldn11OpenStationEv", a_ldn_open_station) { NTRACE();
    LOG("[ldn] OpenStation (state=%d)\n", L.state);
    if (L.state != ST_INITIALIZED) { RET(R_INVALID_STATE); return; }
    L.state = ST_STATION;
    signal_change();
    RET(0);
}
HLE_FUNC("_ZN2nn3ldn12CloseStationEv", a_ldn_close_station) { NTRACE();
    LOG("[ldn] CloseStation (state=%d)\n", L.state);
    if (L.state != ST_STATION && L.state != ST_STATION_CONNECTED && L.state != ST_ERROR) { RET(R_INVALID_STATE); return; }
    to_initialized();
    L.state = ST_INITIALIZED;
    signal_change();
    RET(0);
}

static bool filter_ok(const uint8_t *info, const uint8_t *f) {
    uint32_t flags = rd32(f + 0x5C);
    if ((flags & SF_LOCAL_COMM_ID) && memcmp(info + NI_LOCAL_COMM_ID, f, 8)) return false;
    if ((flags & SF_SCENE_ID) && rd16(info + NI_SCENE_ID) != rd16(f + 0x0A)) return false;
    if ((flags & SF_SESSION_ID) && memcmp(info + NI_SESSION_ID, f + 0x10, 0x10)) return false;
    if ((flags & SF_BSSID) && memcmp(info + NI_BSSID, f + 0x24, 6)) return false;
    return true;
}

// Scan(NetworkInfo *out, int *count, int max, const ScanFilter &, int channel)
HLE_FUNC("_ZN2nn3ldn4ScanEPNS0_11NetworkInfoEPiiRKNS0_10ScanFilterEi", a_ldn_scan) { NTRACE();
    uint32_t out = ARG(0), pcount = ARG(1);
    int max = (int)ARG(2);
    const uint8_t *filter = ARGP(3);
    if (L.state != ST_STATION && L.state != ST_ACCESS_POINT) { RET(R_INVALID_STATE); return; }
    static uint8_t infos[MAX_FOUND][NETINFO_SIZE];
    static LobbyList online;
    struct sockaddr_in addrs[MAX_FOUND];
    uint64_t hubs[MAX_FOUND] = {0};
    pthread_t lt;
    hnet_init();  // (before the thread's first socket call)
    // #117 gating: while joined through the yuzu/eden room, do not pull the native hub's room list on every
    // scan; the native hub link is unreachable here and only produces unreachable warnings.
    bool asked = !yuzu_active() && !yuzu_hosting() && lobby_server(online.server) && !pthread_create(&lt, NULL, lobby_list_thread, &online);
    int n = discover(infos, addrs, 16), k = 0;
    if (asked) {  // the server's hubs after the LAN's (a hub found both ways is joined directly)
        pthread_join(lt, NULL);
        for (int j = 0; j < online.n && n < MAX_FOUND; j++) {
            bool dup = false;
            for (int i = 0; i < n; i++) dup |= !memcmp(infos[i] + NI_BSSID, online.infos[j] + NI_BSSID, 6);
            if (dup) continue;
            memcpy(infos[n], online.infos[j], NETINFO_SIZE);
            addrs[n] = online.addr;
            hubs[n++] = online.ids[j];
        }
    }
    // yuzu room: cached remote LDN networks answered by ScanResp/SyncNetwork over ENet.
    static uint8_t yhost_by_n[MAX_FOUND][4];
    {
        int yn = yuzu_net_count();
        for (int j = 0; j < yn && n < MAX_FOUND; j++) {
            uint8_t yinfo[YUZU_NETINFO_SIZE], yhost[4];
            if (!yuzu_net_info(j, yinfo, yhost)) continue;
            bool dup = false;
            for (int i = 0; i < n; i++) dup |= !memcmp(infos[i] + NI_BSSID, yinfo + NI_BSSID, 6);
            if (dup) continue;
            memcpy(infos[n], yinfo, NETINFO_SIZE);
            // normalize: present remote yuzu networks as joinable LDN networks to the game; a reject policy
            // makes the app layer skip Connect before the HLE call. Keep the original security mode (MHGU
            // advertises mode=1 locally, matching the remote eden snapshots).
            memset(infos[n] + NI_SEC_PARAM, 0, 0x10);
            infos[n][NI_ACCEPT_POLICY] = 0;
            addrs[n] = online.addr;  // placeholder: yuzu networks connect over ENet, not this address
            hubs[n] = YUZU_HUB_MARK;
            memcpy(yhost_by_n[n], yhost, 4);
            n++;
        }
    }
    nfound = 0;
    if (filter) {
        uint64_t fintent; memcpy(&fintent, filter, 8);
        char fsid[33] = {0};
        for (int k = 0; k < 8; k++) snprintf(fsid + k * 2, 3, "%02x", filter[0x10 + k]);
        LOG("[ldn] scan filter: flags=%08x intent=%016llx scene=%u session=%s\n",
            rd32(filter + 0x5C), (unsigned long long)fintent, rd16(filter + 0x0A), fsid);
    }
    for (int i = 0; i < n; i++) {
        if (!info_sane(infos[i])) {
            if (hubs[i] == YUZU_HUB_MARK)
                LOG("[ldn] yuzu snapshot rejected: info_sane ssid_len=%u max=%u n=%u adv=%u\n",
                    infos[i][NI_SSID], infos[i][NI_NODE_MAX], infos[i][NI_NODE_COUNT], rd16(infos[i] + NI_ADV_SIZE));
            continue;
        }
        if (!filter_ok(infos[i], filter)) { if (hubs[i] == YUZU_HUB_MARK) { dump_netinfo("yuzu snapshot filtered out", infos[i]); } continue; }
        // A full yuzu snapshot (count >= max, stale or real) makes the app sit on "connecting" without ever
        // issuing Connect: the station-side HLE has no timeout to fall back on. Keep full rooms out of the list
        // entirely; only networks with a free slot (count < max) are offered to the game. Native LAN/hub rooms
        // keep their host-side refuse fallback and are not filtered here.
        if (hubs[i] == YUZU_HUB_MARK && infos[i][NI_NODE_COUNT] >= infos[i][NI_NODE_MAX]) {
            LOG("[ldn] yuzu snapshot full: %u/%u, hidden from station list\n",
                infos[i][NI_NODE_COUNT], infos[i][NI_NODE_MAX]);
            continue;
        }
        if (hubs[i] == YUZU_HUB_MARK) dump_netinfo("yuzu snapshot", infos[i]);
        memcpy(found[nfound].bssid, infos[i] + NI_BSSID, 6);
        memcpy(found[nfound].session, infos[i] + NI_SESSION_ID, 16);
        memcpy(found[nfound].info, infos[i], NETINFO_SIZE);
        found[nfound].hub = hubs[i];
        if (hubs[i] == YUZU_HUB_MARK) memcpy(found[nfound].yhost, yhost_by_n[i], 4);
        found[nfound++].addr = addrs[i];
        if (k < max) memcpy((uint8_t *)G2H(out) + (size_t)k++ * NETINFO_SIZE, infos[i], NETINFO_SIZE);
    }
    if (pcount) ST32(pcount, k);
    static int last = -1, last_online = -1, last_max = -1;
    int listed = asked && online.state == HUB_ONLINE ? online.n : 0;
    if (nfound != last || listed != last_online || max != last_max) {
        LOG("[ldn] scan: %d network(s) found (%d listed on the hub server), %d given to the game (room for %d)\n",
            nfound, listed, k, max);
        last = nfound, last_online = listed, last_max = max;
    }
    RET(0);
}

#include "clean_join570.h"
static uint32_t join_scanned570(int i,const uint8_t *info,const uint8_t *user,uint16_t lcv);
static uint32_t connect_network(const uint8_t *info, const uint8_t *user, uint16_t lcv) {
    LOG("[ldn] connect_network: state=%d nfound=%d bssid=%02x:%02x:%02x:%02x:%02x:%02x cnt=%u max=%u\n",
        L.state, nfound, info[NI_BSSID], info[NI_BSSID+1], info[NI_BSSID+2], info[NI_BSSID+3],
        info[NI_BSSID+4], info[NI_BSSID+5], info[NI_NODE_COUNT], info[NI_NODE_MAX]);
    if (L.state != ST_STATION) { LOG("[ldn] connect rejected: R_INVALID_STATE (state=%d)\n", L.state); return R_INVALID_STATE; }
    int i = 0;
    while (i < nfound && memcmp(found[i].bssid, info + NI_BSSID, 6)) i++;
    if (i == nfound) { LOG("[ldn] connect rejected: R_CONNECT_NOT_FOUND\n"); return R_CONNECT_NOT_FOUND; }

    const bool clean=config_live_clean_join570() && public_target570(found[i].info);
    if(clean && !prepare_public570())return R_CONNECT_FAILURE;
    uint32_t result=join_scanned570(i,info,user,lcv);
    if(clean && result)cheats_pause570(false);
    return result;
}
static uint32_t join_scanned570(int i,const uint8_t *info,const uint8_t *user,uint16_t lcv) {
    // ConnectPrivate passes only a session id; fall back to the full snapshot cached at scan time.
    uint8_t snapshot[NETINFO_SIZE];
    memcpy(snapshot, info, NETINFO_SIZE);
    bool have_nodes = false;
    for (int k = 0; k < MAX_NODES; k++) if (node_at(snapshot, k)[NODE_CONNECTED]) { have_nodes = true; break; }
    if (!have_nodes) {
        memcpy(snapshot, found[i].info, NETINFO_SIZE);
        LOG("[ldn] connect: inbound info had no node table, using cached snapshot (found %d)\n", i);
    }

    // yuzu ENet room: there is no real TCP/UDP link to a host. Adopt the cached snapshot as a virtual station
    // network; outbound game packets ride the room's ProxyPacket, inbound arrive through ldn_yuzu_deliver.
    if (found[i].hub == YUZU_HUB_MARK) {
        uint8_t max = snapshot[NI_NODE_MAX], cnt = snapshot[NI_NODE_COUNT];
        // Route A: the room snapshot lists every member including us. Drop our own room-assigned fake IP so
        // it does not appear as a remote ghost node; our own slot is taken below.
        uint8_t myb[4] = {0};
        bool have_my = yuzu_my_ip(myb) && myb[0] && myb[1];
        uint32_t own_mine = 0;
        if (have_my) own_mine = (uint32_t)myb[0] << 24 | (uint32_t)myb[1] << 16 | (uint32_t)myb[2] << 8 | myb[3];
        if (have_my) {
            cnt = 0;
            for (int k = 0; k < MAX_NODES; k++) {
                uint8_t *nk = node_at(snapshot, k);
                if (!nk[NODE_CONNECTED]) continue;
                if (rd_node_ip(nk + NODE_IP) == own_mine) { memset(nk, 0, NODE_SIZE); continue; }
                cnt++;
            }
            snapshot[NI_NODE_COUNT] = cnt;
        }
        int node = -1;  // first free slot after dropping our own ghost entry
        for (int k = 0; k < MAX_NODES; k++)
            if (!node_at(snapshot, k)[NODE_CONNECTED]) { node = k; break; }
        if (node < 1 || node >= MAX_NODES || node > max) {
            LOG("[ldn] yuzu connect: no free node slot (count=%u max=%u)\n", cnt, max);
            return R_TOO_MANY_PLAYERS;
        }
        uint32_t host_u32 = 0;
        for (int k = 0; k < MAX_NODES; k++) {
            uint8_t *nd = node_at(snapshot, k);
            if (nd[NODE_CONNECTED]) {
                host_u32 = rd_node_ip(nd + NODE_IP);
                break;
            }
        }
        // Route A: the snapshot carries eden-segment (192.168.x.y) node IPs; keep that segment internally,
        // no remap to a native 169.254 segment (u32 internal order, same as ipstr()).
        uint32_t subnet = eden_u32_to_native(host_u32) & 0xFFFFFF00u;
        if (!subnet) subnet = 0xC0A80100u;
        // Prefer the fake IP the room assigned us in IdJoinSuccess; picking a free low ourselves can collide
        // with a Hunter node that arrives later via SyncNetwork. Fall back to a free low only if no my_ip.
        uint32_t own;
        if (have_my) {
            own = own_mine;
            subnet = own & 0xFFFFFF00u;
        } else {
            // Host occupies .1; stations take .2 upward. Scan the snapshot's used node lows and pick a free
            // low so our own IP never collides with the host's .1.
            uint32_t own_low = 2;
            for (int k = 0; k < MAX_NODES; k++) {
                uint8_t *nk = node_at(snapshot, k);
                if (nk[NODE_CONNECTED]) {
                    uint32_t nl = eden_u32_to_native(rd_node_ip(nk + NODE_IP)) & 0xFFu;
                    if (nl >= own_low) own_low = nl + 1;
                }
            }
            if (own_low < 2) own_low = 2;
            if (own_low > 254) own_low = 2;
            own = subnet | own_low;
        }
        if (L.mac[0] == 0 && L.mac[1] == 0 && L.mac[2] == 0 && L.mac[3] == 0 && L.mac[4] == 0 && L.mac[5] == 0) {
            rand_bytes(L.mac, 6);
            L.mac[0] = (uint8_t)((L.mac[0] & 0xFC) | 0x02);
        }
        L.lcv = lcv;
        pthread_mutex_lock(&L.mu);
        memcpy(L.info, snapshot, NETINFO_SIZE);
        // Keep every snapshot remote node IP on its eden 192.168 segment (route A: no prefix remap). Drop any
        // leftover entry that still carries our own fake IP (ghost node), keeping the remote table clean.
        for (int k = 0; k < MAX_NODES; k++) {
            uint8_t *nk = node_at(L.info, k);
            if (nk[NODE_CONNECTED]) {
                uint32_t nip = eden_u32_to_native(rd_node_ip(nk + NODE_IP));
                if (have_my && nip == own_mine) { memset(nk, 0, NODE_SIZE); continue; }
                wr32(nk + NODE_IP, nip);
            }
        }
        uint8_t *nd = node_at(L.info, node);
        memset(nd, 0, NODE_SIZE);
        wr32(nd + NODE_IP, own);
        memcpy(nd + NODE_MAC, L.mac, 6);
        nd[NODE_ID] = (uint8_t)node;
        nd[NODE_CONNECTED] = 1;
        memcpy(nd + NODE_NAME, user, 0x20);
        wr16(nd + NODE_LCV, lcv);
        if (L.info[NI_NODE_COUNT] < (uint8_t)(node + 1)) L.info[NI_NODE_COUNT] = (uint8_t)(node + 1);
        info_sane(L.info);
        L.own_ip = own;
        L.subnet = subnet;
        // Cache our own slot so a later SyncNetwork回灌 can rebuild it after the own-IP ghost entry is dropped.
        L.own_slot = (uint8_t)node;
        memcpy(L.own_mac, L.mac, 6);
        memcpy(L.own_name, user, 0x20);
        L.own_lcv = lcv;
        memcpy(L.own_yhost, found[i].yhost, 4);
        // Record the adopted room's identity; the room backend filters inbound foreign snapshots on direct joins only.
        yuzu_attr_note(snapshot + NI_SESSION_ID, snapshot + NI_BSSID);
        pthread_mutex_init(&L.up.wmu, NULL);
        L.up.s = BADSOCK;
        L.up.alive = true;
        L.up.virt = true;
        L.up.ip = subnet | 1;
        L.up.token = 0;
        L.up.udp_up = false;
        L.up.udp_rx_ns = 0;
        L.up.has_thread = false;
        L.up.relay_pair = 0;
        L.up.relay_secret = 0;
        L.state = ST_STATION_CONNECTED;
        L.reason = DR_NONE;
        for (int k = 0; k < MAX_NODES; k++) {
            uint8_t *nk = node_at(L.info, k);
            if (nk[NODE_CONNECTED]) {
                char nm[0x21] = {0};
                memcpy(nm, nk + NODE_NAME, 0x20);
                LOG("[ldn] yuzu node[%d] ip=%s id=%u name=%.20s\n",
                    k, ipstr(rd32(nk + NODE_IP)), nk[NODE_ID], nm);
            }
        }
        pthread_mutex_unlock(&L.mu);
        vsock_dump_sockets("yuzu station connected");

        uint8_t nodeblob[YUZU_NODEINFO_SIZE];
        memset(nodeblob, 0, sizeof nodeblob);
        wr32(nodeblob + NODE_IP, native_u32_to_eden(own));
        memcpy(nodeblob + NODE_MAC, L.mac, 6);
        nodeblob[NODE_ID] = (uint8_t)node;
        nodeblob[NODE_CONNECTED] = 1;
        memcpy(nodeblob + NODE_NAME, user, 0x20);
        wr16(nodeblob + NODE_LCV, lcv);
        yuzu_send_connect(found[i].yhost, nodeblob);
        LOG("[ldn] yuzu virtual station: node %d ip=%s subnet=%s (host %u.%u.%u.%u)\n",
            node, ipstr(own), ipstr(subnet), found[i].yhost[0], found[i].yhost[1],
            found[i].yhost[2], found[i].yhost[3]);
        signal_change();
        return 0;
    }

    hsock s;
    uint32_t pair = 0;
    uint64_t secret = 0;
    if (found[i].hub) {
        uint32_t r = lobby_join(&found[i].addr, found[i].hub, &s, &pair, &secret);
        if (r) return r;
    } else if ((s = connect_to(&found[i].addr, 3000)) == BADSOCK) {
        LOG("[ldn] can't reach the host at %s\n", inet_ntoa(found[i].addr.sin_addr));
        return R_CONNECT_TIMEOUT;
    }
    L.lcv = lcv;
    Hello h = make_hello(false, user);
    static uint8_t buf[MAX_FRAME];
    uint8_t type;
    int n;
    hset_timeout(s, 5000);
    if (!frame_send(s, F_HELLO, &h, sizeof h, NULL, 0) || (n = frame_recv(s, &type, buf)) < 4) {
        hclose(s);
        return R_CONNECT_TIMEOUT;
    }
    if (type == F_REFUSE) {
        hclose(s);
        uint32_t r = rd32(buf);
        LOG("[ldn] the host refused (result %#x)\n", r);
        return (r & 0x1FF) == 203 ? r : R_CONNECT_REJECTED;  // (an nn::ldn result only)
    }
    int node = buf[0];
    if (type != F_WELCOME || n < 8 + NETINFO_SIZE || node < 1 || node >= MAX_NODES || !info_sane(buf + 8) ||
        !node_at(buf + 8, node)[NODE_CONNECTED]) {
        hclose(s);
        return R_CONNECT_FAILURE;
    }
    hset_timeout(s, 0);
    pthread_mutex_lock(&L.mu);
    memcpy(L.info, buf + 8, NETINFO_SIZE);
    L.own_ip = rd32(node_at(L.info, node) + NODE_IP);
    L.subnet = L.own_ip & 0xFFFFFF00u;
    pthread_mutex_init(&L.up.wmu, NULL);
    L.up.s = s, L.up.alive = true, L.up.virt = false, L.up.ip = L.subnet | 1;
    L.up.token = rd32(buf + 4), L.up.udp_up = false, L.up.udp_rx_ns = 0;
    L.up.relay_pair = pair, L.up.relay_secret = secret;
    L.state = ST_STATION_CONNECTED, L.reason = DR_NONE;
    pthread_mutex_unlock(&L.mu);
    L.up.has_thread = pthread_create(&L.up.th, NULL, uplink_thread, NULL) == 0;
    // UDP to the same address and port as the TCP connection (the host's hello answers tell whether it gets through)
    L.us = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (L.us != BADSOCK && !connect(L.us, (const struct sockaddr *)&found[i].addr, sizeof found[i].addr)) {
        L.uth_run = true;
        if (pthread_create(&L.uth, NULL, station_udp_thread, NULL)) { hclose(L.us); L.us = BADSOCK; }
    } else if (L.us != BADSOCK) {
        hclose(L.us);
        L.us = BADSOCK;
    }
    if (pair) LOG("[ldn] joined a hub through the hub server as %s (node %d)\n", ipstr(L.own_ip), node);
    else LOG("[ldn] joined %s's network as %s (node %d)\n", inet_ntoa(found[i].addr.sin_addr), ipstr(L.own_ip), node);
    signal_change();
    return 0;
}

// Connect(const NetworkInfo &, const SecurityConfig &, const UserConfig &, int version, ConnectOption)
HLE_FUNC("_ZN2nn3ldn7ConnectERKNS0_11NetworkInfoERKNS0_14SecurityConfigERKNS0_10UserConfigEiNS0_13ConnectOptionE", a_ldn_connect) { NTRACE();
    RET(connect_network(ARGP(0), ARGP(2), (uint16_t)ARG(3)));
}
HLE_FUNC("_ZN2nn3ldn7ConnectERKNS0_11NetworkInfoERKNS0_14SecurityConfigERKNS0_10UserConfigEi", a_ldn_connect2) { NTRACE();
    RET(connect_network(ARGP(0), ARGP(2), (uint16_t)ARG(3)));
}
// ConnectPrivate(config, security, SecurityParameter, user, int version, ConnectOption): a network known by its
// session id (from the scan list)
static uint32_t connect_private(Cpu *c) {
    const uint8_t *session = (const uint8_t *)ARGP(2) + 0x10;
    for (int i = 0; i < nfound; i++)
        if (!memcmp(found[i].session, session, 0x10)) {
            uint8_t info[NETINFO_SIZE];
            memcpy(info, found[i].info, NETINFO_SIZE);
            LOG("[ldn] ConnectPrivate: matched found %d hub=%llu\n", i, (unsigned long long)found[i].hub);
            return connect_network(info, ARGP(3), (uint16_t)STK(0));
        }
    LOG("[ldn] ConnectPrivate: no scanned network has that session\n");
    return R_CONNECT_NOT_FOUND;
}
HLE_FUNC("_ZN2nn3ldn14ConnectPrivateERKNS0_13NetworkConfigERKNS0_14SecurityConfigERKNS0_17SecurityParameterERKNS0_10UserConfigEiNS0_13ConnectOptionE",
         a_ldn_connect_private) {
    RET(connect_private(c));
}

HLE_FUNC("_ZN2nn3ldn10DisconnectEv", a_ldn_disconnect) { NTRACE();
    LOG("[ldn] Disconnect (state=%d reason=%d)\n", L.state, L.reason);
    if (L.state != ST_STATION_CONNECTED && L.state != ST_ERROR) { RET(R_INVALID_STATE); return; }
    station_leave();
    if (cheats_paused570()) cheats_pause570(false);
    L.state = ST_STATION, L.reason = DR_BY_USER;
    L.own_ip = L.subnet = 0;
    L.own_slot = 0;
    memset(L.own_mac, 0, 6);
    memset(L.own_name, 0, 0x20);
    L.own_lcv = 0;
    memset(L.own_yhost, 0, 4);
    yuzu_nets_clear();
    yuzu_probe_reset();
    signal_change();
    RET(0);
}
