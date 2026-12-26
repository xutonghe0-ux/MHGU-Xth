// yuzu/eden room backend: ENet client, eden packet adaptation to the native VPacket/vsock layer.
// Station only. Data-plane mapping and control-plane timing are first-version and marked for on-device verification.
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netdb.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
#include <jni.h>

#include <enet/enet.h>
#include <zstd.h>

#include "yuzu_room.h"
#include "ypacket.h"
#include "net.h"
#include "config.h"
#include "overlay.h"
#include "rt.h"

#include <SDL3/SDL.h>

// ---- room message types (eden room.h) ----
enum {
    IdJoinRequest = 1, IdJoinSuccess, IdRoomInformation, IdSetGameInfo, IdProxyPacket, IdLdnPacket, IdChatMessage,
    IdNameCollision, IdIpCollision, IdVersionMismatch, IdWrongPassword, IdCloseRoom, IdRoomIsFull, IdStatusMessage,
    IdHostKicked, IdHostBanned, IdModKick, IdModBan, IdModUnban, IdModGetBanList, IdModBanListResponse,
    IdModPermissionDenied, IdModNoSuchUser, IdJoinSuccessAsMod,
};

// LDN packet types (eden ldn_types.h)
enum { LdnScan, LdnScanResp, LdnConnect, LdnSyncNetwork, LdnDisconnect, LdnDestroyNetwork };

// socket endpoints (eden common/socket_types.h: Domain{Unspecified,INET}; Protocol{Unspecified,IP,ICMP,TCP,UDP})
enum { DomainUnspecified, DomainINET };
enum { ProtoUnspecified, ProtoIP, ProtoICMP, ProtoTCP, ProtoUDP };

#define NUM_CHANNELS 1
#define CONNECT_TIMEOUT_MS 5000
#define MAX_PAYLOAD 65536
#define ZSTD_LEVEL 3
#define NAME_COLLISION_BACKOFF_NS (10000000000ull)  // 10 s: wait for the old slot to be reclaimed before retrying
#define LEAVE_DRAIN_MS 1000                          // graceful-disconnect drain budget before force reset
#define SERVICE_TIMEOUT_MS 5                         // network-thread enet_host_service timeout, client room_thread + host_server_thread (eden room_member/room.cpp 5 ms)
#define SEND_Q_MAX 128                               // cap on pending reliable packets handed off from the guest thread

// Pending reliable packet handed off from the guest/send thread to room_thread.
// ENet host/peer are touched only by room_thread; the queue itself is guarded by send_mu.
typedef struct {
    uint8_t *data;
    uint32_t len;
} PendingSend;

// MHGU base title id (runtime/kernel.c TITLE_ID) and the local build version (main v1.4.0, build id FB08F1D20FD1204F).
// Reported on IdSetGameInfo so the room/host can match the same game and update version.
#define MHGU_TITLE_ID 0x0100770008DD8000ull
#define MHGU_GAME_NAME "Monster Hunter Generations Ultimate"
#define MHGU_GAME_VERSION "1.4.0"

// One connected member on our host side (mirrors eden Room::Member). Stage B tracks peer + identity + fake IP;
// game_info fills in from IdSetGameInfo.
#define HOST_MAX_MEMBERS 64
typedef struct {
    ENetPeer *peer;
    uint8_t fake_ip[4];
    char nickname[33];
    char game_name[64];
    uint64_t game_id;
    char game_version[32];
    char username[33];
    char display_name[33];
    char avatar_url[128];
    bool used;
} HostMember;

static void *host_server_thread(void *arg);
static const char *ldn_name(int t);

typedef struct {
    pthread_mutex_t mu;
    pthread_mutex_t send_mu;
    int state, err;
    ENetHost *client;
    ENetPeer *server;
    pthread_t th;
    volatile bool has_thread, running;
    pthread_t conn_th;            // background handshake thread: create/connect/await CONNECT off the UI thread
    volatile bool conn_has_thread, conn_running;
    char nick[33], password[65], token[128];
    uint8_t my_ip[4];
    YuzuRoomInfo room;

    PendingSend *send_q;
    int send_n, send_cap;

    int lobby_state;
    YuzuLobbyEntry lobby[YUZU_LOBBY_MAX];
    int lobby_n;

    uint64_t joined_ns;  // plat_now_ns() when IdJoinSuccess arrived; 0: not joined
    int scan_tries;      // LdnScan probes already sent this session

    // Last attempted room, for rejoin after a background drop (F: keep alive while in front; rejoin on resume).
    char last_host[64];
    uint16_t last_port;
    char last_password[65], last_token[128];
    bool direct_join;   // this join came from manual IP entry (YuzuHost), not the HTTP lobby list
    bool last_direct;   // preserved across a background-drop rejoin
    // Attribution of the room our station actually connected to (direct joins only): inbound snapshots whose
    // session_id/bssid differ are foreign APs on the same relay and must not overwrite our local table.
    bool attr_set;
    uint8_t join_session[16];
    uint8_t join_bssid[6];

    // Name-collision backoff: do not immediately retry the same room while the old slot may still linger.
    uint64_t collision_ns;
    char collision_host[64];
    uint16_t collision_port;

    // ---- host side: our own room announced to the web hub (stage A: control plane only) ----
    pthread_t host_th;
    bool host_has_thread, host_running;
    char host_room_id[65];     // hub-issued room id (response "id" = externalGuid); empty: not registered
    char host_address[64];     // hub-returned public address (response "address")
    char host_name[64];
    char host_description[128];
    char host_password[65];
    uint16_t host_port;
    uint32_t host_max_players;
    char host_lobby_url[256];

    // ---- host ENet server (stage B: accept members and answer the join handshake) ----
    ENetHost *host_server;
    pthread_t host_server_th;
    bool host_server_has_thread, host_server_running;
    HostMember host_members[HOST_MAX_MEMBERS];
} YuzuState;

static YuzuState Y = {0};

// Cached remote LDN networks answered by ScanResp/SyncNetwork. Each entry keeps the full 0x480 NetworkInfo so
// the native scan HLE can list it; the native side does NOT adopt it as its own network until Connect.
#define YUZU_MAX_NETS 8
static struct { bool used; uint8_t host_ip[4]; uint8_t info[YUZU_NETINFO_SIZE]; } nets[YUZU_MAX_NETS];
static int nets_n;

static void nets_clear(void) {
    pthread_mutex_lock(&Y.mu);
    nets_n = 0;
    for (int i = 0; i < YUZU_MAX_NETS; i++) nets[i].used = false;
    pthread_mutex_unlock(&Y.mu);
}

// LDN teardown path: drop cached remote AP snapshots so a re-scan after leaving a room does not list stale
// ghost networks. The BSSID dedupe in nets_upsert is unchanged; this only empties the cache on leave.
void yuzu_nets_clear(void) { nets_clear(); }

// LDN teardown path: re-arm the 3-scan probe quota when we leave an LDN network but stay joined to the ENet
// room. scan_tries/joined_ns are otherwise only refilled on JoinSuccess / yuzu_leave; without this, a station
// that left the LDN network inside the same relay session stops probing for the rest of the session and only
// a game restart (which tears down the ENet session) reopens discovery. No-op when not joined to a room.
void yuzu_probe_reset(void) {
    pthread_mutex_lock(&Y.mu);
    if (Y.state == YUZU_JOINED && Y.server != NULL) {
        Y.scan_tries = 0;
        Y.joined_ns = plat_now_ns();
    }
    pthread_mutex_unlock(&Y.mu);
}

// NetworkInfo offsets (match ldn.c NI_SESSION_ID=0x10, NI_BSSID=0x20).
#define NETINFO_SESSION 0x10
#define NETINFO_BSSID 0x20
static void nets_upsert(const uint8_t host_ip[4], const uint8_t *info) {
    pthread_mutex_lock(&Y.mu);
    int slot = -1;
    // Dedupe by BSSID, not sender fake IP: every member in one room forwards the same host NetworkInfo, so
    // keying on lip would split one room into several discoverable networks and make the game pick a stale one.
    for (int i = 0; i < nets_n; i++)
        if (nets[i].used && !memcmp(nets[i].info + NETINFO_BSSID, info + NETINFO_BSSID, 6)) { slot = i; break; }
    if (slot < 0) {
        if (nets_n >= YUZU_MAX_NETS) slot = nets_n - 1;  // overwrite oldest when full
        else slot = nets_n++;
    }
    nets[slot].used = true;
    memcpy(nets[slot].host_ip, host_ip, 4);
    memcpy(nets[slot].info, info, YUZU_NETINFO_SIZE);
    pthread_mutex_unlock(&Y.mu);
}

// Station connect adopted this snapshot: remember its room identity so inbound foreign AP snapshots on the
// same relay can be rejected. No-op for lobby joins (direct_join=false), which keep the legacy unfiltered path.
void yuzu_attr_note(const uint8_t session[16], const uint8_t bssid[6]) {
    if (!session || !bssid) return;
    pthread_mutex_lock(&Y.mu);
    if (!Y.direct_join) { pthread_mutex_unlock(&Y.mu); return; }
    memcpy(Y.join_session, session, 16);
    memcpy(Y.join_bssid, bssid, 6);
    Y.attr_set = true;
    pthread_mutex_unlock(&Y.mu);
}

// True only for a direct join whose recorded room identity differs from this inbound snapshot's. Lobby joins
// and not-yet-attributed sessions return false (no filtering).
static bool attr_mismatch(const uint8_t *info) {
    pthread_mutex_lock(&Y.mu);
    bool set = Y.attr_set;
    uint8_t sess[16], bss[6];
    if (set) { memcpy(sess, Y.join_session, 16); memcpy(bss, Y.join_bssid, 6); }
    pthread_mutex_unlock(&Y.mu);
    if (!set) return false;
    return memcmp(info + NETINFO_SESSION, sess, 16) != 0 || memcmp(info + NETINFO_BSSID, bss, 6) != 0;
}

int yuzu_net_count(void) {
    pthread_mutex_lock(&Y.mu);
    int n = nets_n;
    pthread_mutex_unlock(&Y.mu);
    return n;
}

bool yuzu_net_info(int i, uint8_t out[YUZU_NETINFO_SIZE], uint8_t out_host_ip[4]) {
    pthread_mutex_lock(&Y.mu);
    bool ok = i >= 0 && i < nets_n && nets[i].used;
    if (ok) {
        memcpy(out, nets[i].info, YUZU_NETINFO_SIZE);
        memcpy(out_host_ip, nets[i].host_ip, 4);
    }
    pthread_mutex_unlock(&Y.mu);
    return ok;
}

static const char *err_text(int e) {
    switch (e) {
    case YERR_NONE: return "";
    case YERR_LOST: return "Connection lost";
    case YERR_NAME_COLLISION: return "Nickname taken";
    case YERR_IP_COLLISION: return "IP collision";
    case YERR_WRONG_VERSION: return "Version mismatch";
    case YERR_WRONG_PASSWORD: return "Wrong password";
    case YERR_ROOM_FULL: return "Room is full";
    case YERR_HOST_BANNED: return "Banned from the room";
    case YERR_KICKED: return "Kicked from the room";
    case YERR_CANT_CONNECT: return "Could not connect";
    case YERR_BAD_NICK: return "Nickname must be 4-20 chars: letters, digits, space, . _ -";
    default: return "Unknown error";
    }
}

// Matches the room server's IsValidNickname regex: ^[ a-zA-Z0-9._-]{4,20}$
static bool nick_valid(const char *n) {
    if (!n) return false;
    size_t len = strlen(n);
    if (len < 4 || len > 20) return false;
    for (size_t i = 0; i < len; i++) {
        char c = n[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              c == ' ' || c == '.' || c == '_' || c == '-'))
            return false;
    }
    return true;
}

// Public wrapper for the panel's nickname pre-check (same rule as the server).
bool yuzu_nick_valid(const char *n) { return nick_valid(n); }

// Best-effort region hint from the room name only (the lobby carries no geo field). Shared by probe ordering
// and the panel's region dot. 1 CN, 2 LATAM, 3 other overseas, 0 unknown. Note: "Asia-四川成都" still matches CN
// via 四川/成都; the bare token "asia" is NOT a SEA marker here.
int yuzu_region(const char *name) {
    if (!name || !*name) return 0;
    char lo[128]; size_t i;
    for (i = 0; i < sizeof lo - 1 && name[i]; i++) lo[i] = (char)tolower((unsigned char)name[i]);
    lo[i] = '\0';
    static const char *near[] = {"cn", "北京", "上海", "电信", "移动", "联通", "出云", "中国", "china", "0110", "卡杨巴", "四川", "成都", "广东", "香港", "阿里"};
    static const char *mid[]  = {"bra", "brasil", "brasilia", "latam", "portuguese", "mexico", "argentina", "chile", "peru", "braskc"};
    static const char *far[]  = {"us east", "us west", "us-", "-us", " us ", "usaeast", "america", "europe", "eu west", "eu main", "eu:", " eu ",
                                 "na east", "na west", "switzerland", "geneva", "japan", "korea", "britain", "germany", "france", "spain",
                                 "sweden", "moscow", "russia", "aus", "au/nz", "australia", "paris", "texas", "ashburn"};
    size_t k;
    for (k = 0; k < sizeof near / sizeof near[0]; k++) if (strstr(lo, near[k])) return 1;
    for (k = 0; k < sizeof mid  / sizeof mid[0];  k++) if (strstr(lo, mid[k]))  return 2;
    for (k = 0; k < sizeof far  / sizeof far[0];  k++) if (strstr(lo, far[k]))  return 3;
    return 0;
}

static bool inited;
void yuzu_init(void) {
    if (!inited) {
        pthread_mutex_init(&Y.mu, NULL);
        pthread_mutex_init(&Y.send_mu, NULL);
        inited = true;
    }
    Y.lobby_state = HUB_UNKNOWN;
}

int yuzu_state(void) { pthread_mutex_lock(&Y.mu); int s = Y.state; pthread_mutex_unlock(&Y.mu); return s; }
int yuzu_error(void) { pthread_mutex_lock(&Y.mu); int e = Y.err; pthread_mutex_unlock(&Y.mu); return e; }
const YuzuRoomInfo *yuzu_room(void) { return &Y.room; }
// Snapshot the room under Y.mu for a reader (panel thread) to walk without tearing the ~87KB members table
// while the ENet handler overwrites Y.room.
void yuzu_room_copy(YuzuRoomInfo *out) {
    if (!out) return;
    pthread_mutex_lock(&Y.mu);
    *out = Y.room;
    pthread_mutex_unlock(&Y.mu);
}
const char *yuzu_state_text(void) {
    pthread_mutex_lock(&Y.mu);
    int st = Y.state, er = Y.err;
    pthread_mutex_unlock(&Y.mu);
    switch (st) {
    case YUZU_IDLE: return "Not connected";
    case YUZU_JOINING: return "Connecting…";
    case YUZU_JOINED: return Y.room.name[0] ? Y.room.name : "In room";
    case YUZU_HOSTING: return Y.host_name[0] ? Y.host_name : "Hosting room";
    case YUZU_ERROR: return err_text(er);
    default: return "";
    }
}
bool yuzu_active(void) {
    pthread_mutex_lock(&Y.mu);
    bool ok = (Y.state == YUZU_JOINED && Y.server != NULL);
    pthread_mutex_unlock(&Y.mu); return ok;
}
bool yuzu_hosting(void) {
    pthread_mutex_lock(&Y.mu);
    bool ok = (Y.state == YUZU_HOSTING && Y.host_running);
    pthread_mutex_unlock(&Y.mu); return ok;
}

// The fake IP the room assigned us in IdJoinSuccess. Returns false when not joined.
bool yuzu_my_ip(uint8_t out[4]) {
    pthread_mutex_lock(&Y.mu);
    bool ok = (Y.state == YUZU_JOINED && Y.server != NULL);
    if (ok) memcpy(out, Y.my_ip, 4);
    pthread_mutex_unlock(&Y.mu);
    return ok;
}

// Mean ENet round trip time (ms) to the room host; 0 when not joined / not measured yet.
uint32_t yuzu_rtt_ms(void) {
    uint32_t rtt = 0;
    pthread_mutex_lock(&Y.mu);
    if (Y.server) rtt = Y.server->roundTripTime;
    pthread_mutex_unlock(&Y.mu);
    return rtt;
}

// ---- IP mapping (route A / line-jia): identity. The internal stack keeps the eden fake IPs (192.168.i.j)
// end to end; there is no 169.254 native segment to translate into anymore. Helpers kept so call sites
// stay unchanged. ----
static void eden_to_mhgu_ip(const uint8_t e[4], uint8_t m[4]) {
    memcpy(m, e, 4);
}
static void mhgu_to_eden_ip(const uint8_t m[4], uint8_t e[4]) {
    memcpy(e, m, 4);
}
// VPacket IPs are host-order u32 (same as L.own_ip / L.subnet in ldn.c): build/break them directly, no byte swap.
static uint32_t ip4_to_u32(const uint8_t b[4]) {
    return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
}
static void u32_to_ip4(uint32_t v, uint8_t b[4]) {
    b[0] = (uint8_t)(v >> 24); b[1] = (uint8_t)(v >> 16); b[2] = (uint8_t)(v >> 8); b[3] = (uint8_t)v;
}

// ---- pending send queue (B: guest thread enqueues, room_thread drains) ----
static void send_enqueue(const void *data, uint32_t len) {
    if (!data || len == 0) return;
    uint8_t *copy = (uint8_t *)malloc(len);
    if (!copy) return;
    memcpy(copy, data, len);
    pthread_mutex_lock(&Y.send_mu);
    if (Y.send_n >= SEND_Q_MAX) {
        free(copy);
        pthread_mutex_unlock(&Y.send_mu);
        return;
    }
    if (Y.send_n >= Y.send_cap) {
        int cap = Y.send_cap ? Y.send_cap * 2 : 16;
        PendingSend *q = (PendingSend *)realloc(Y.send_q, (size_t)cap * sizeof(PendingSend));
        if (!q) { free(copy); pthread_mutex_unlock(&Y.send_mu); return; }
        Y.send_q = q; Y.send_cap = cap;
    }
    Y.send_q[Y.send_n].data = copy;
    Y.send_q[Y.send_n].len = len;
    Y.send_n++;
    pthread_mutex_unlock(&Y.send_mu);
}

// Called only from room_thread: swap the queue out, then create/send ENet packets there.
static void send_drain(void) {
    PendingSend *take = NULL;
    int take_n = 0;
    pthread_mutex_lock(&Y.send_mu);
    take = Y.send_q; take_n = Y.send_n;
    Y.send_q = NULL; Y.send_n = 0; Y.send_cap = 0;
    pthread_mutex_unlock(&Y.send_mu);
    if (!take) return;

    pthread_mutex_lock(&Y.mu);
    bool can_send = Y.server != NULL && (Y.state == YUZU_JOINED || Y.state == YUZU_JOINING);
    pthread_mutex_unlock(&Y.mu);
    int sent = 0;
    for (int i = 0; i < take_n; i++) {
        if (can_send) {
            ENetPacket *ep = enet_packet_create(take[i].data, take[i].len, ENET_PACKET_FLAG_RELIABLE);
            if (ep) { enet_peer_send(Y.server, 0, ep); sent++; }
        }
        free(take[i].data);
    }
    free(take);
    if (sent > 0 && Y.client) enet_host_flush(Y.client);
}

// ---- raw reliable send: enqueue only; actual ENet send happens in room_thread ----
static void send_raw(YPacket *p) {
    pthread_mutex_lock(&Y.mu);
    bool ok = Y.server != NULL && (Y.state == YUZU_JOINED || Y.state == YUZU_JOINING);
    pthread_mutex_unlock(&Y.mu);
    if (!ok) return;
    send_enqueue(yp_data(p), yp_size(p));
}

static void send_join_request(void) {
    YPacket p; yp_init(&p);
    yp_w8(&p, IdJoinRequest);
    yp_str(&p, Y.nick);
    uint8_t nopref[4] = {0xFF, 0xFF, 0xFF, 0xFF};  // NoPreferredIP: let the room assign our fake IP
    yp_ip4(&p, nopref);
    yp_w32(&p, 1);  // network_version
    yp_str(&p, Y.password);
    yp_str(&p, Y.token);
    send_raw(&p);
    yp_free(&p);
}

static void send_game_info(void) {
    YPacket p; yp_init(&p);
    yp_w8(&p, IdSetGameInfo);
    yp_str(&p, MHGU_GAME_NAME);
    yp_w64(&p, MHGU_TITLE_ID);
    yp_str(&p, MHGU_GAME_VERSION);
    send_raw(&p);
    yp_free(&p);
}

// ---- LdnPacket: control-plane NetworkInfo / node info, symmetric to handle_ldn ----
// type: LdnScan/LdnScanResp/LdnConnect/LdnSyncNetwork/LdnDisconnect/LdnDestroyNetwork.
// lip/rip are the room's eden fake addresses (192.168.x.y); route A keeps them as-is, no segment swap.
static void send_ldn_packet(uint8_t type, const uint8_t rip[4], uint8_t bcast, const void *blob, uint32_t blob_len) {
    if (!Y.server) {
        if (yuzu_hosting()) {
            static int host_ldn_tx = 0;
            if (++host_ldn_tx <= 8)
                LOG("[host] native outbound LdnPacket %s to %u.%u.%u.%u bcast=%u blob=%u (relay pending)\n",
                    ldn_name(type), rip[0], rip[1], rip[2], rip[3], bcast, blob_len);
        }
        return;
    }
    YPacket p; yp_init(&p);
    yp_w8(&p, IdLdnPacket);
    yp_w8(&p, type);
    yp_ip4(&p, Y.my_ip);
    yp_ip4(&p, rip);
    yp_w8(&p, bcast);
    yp_w32(&p, blob_len);
    if (blob_len) yp_bytes(&p, blob, blob_len);
    send_raw(&p);
    yp_free(&p);
}

// Probe: after joining, ask the room's hosts which LDN networks exist (LdnScan broadcast). The eden/yuzu
// host only pushes a SyncNetwork/ScanResp to a member that has scanned, so without this we stay out of every
// network. First-version probe: empty ScanFilter blob; on-device logs tell whether the host answers at all.
static void maybe_probe_scan(void) {
    if (!yuzu_active() || !Y.joined_ns || Y.scan_tries >= 3) return;
    uint64_t now = plat_now_ns();
    if (now - Y.joined_ns < 1500000000ull) return;  // 1.5 s after JoinSuccess
    static const uint8_t bc[4] = {192, 168, 1, 255};
    send_ldn_packet(LdnScan, bc, 1, NULL, 0);
    Y.scan_tries++;
    Y.joined_ns = now;  // next probe 2 s later
    LOG("[yuzu] sent LdnScan probe #%d (my_ip=%d.%d.%d.%d)\n", Y.scan_tries,
        Y.my_ip[0], Y.my_ip[1], Y.my_ip[2], Y.my_ip[3]);
}

// AP reverse path: periodically announce our local NetworkInfo to the room so other members discover us
// even before they send a Scan probe.
static void maybe_publish_ap(void) {
    if (!yuzu_active()) return;
    static uint64_t last_pub = 0;
    uint64_t now = plat_now_ns();
    if (last_pub && now - last_pub < 2000000000ull) return;  // 2 s between announcements
    uint8_t snap[YUZU_NETINFO_SIZE];
    if (ldn_yuzu_local_ap(snap, sizeof snap)) {
        static const uint8_t bc[4] = {192, 168, 1, 255};
        send_ldn_packet(LdnSyncNetwork, bc, 1, snap, sizeof snap);
        last_pub = now;
        LOG("[yuzu] published local AP snapshot to room (%u/%u nodes)\n", snap[0x67], snap[0x66]);
    }
}

void yuzu_send_connect(const uint8_t host_ip[4], const uint8_t node[YUZU_NODEINFO_SIZE]) {
    send_ldn_packet(LdnConnect, host_ip, 0, node, YUZU_NODEINFO_SIZE);
    LOG("[yuzu] sent LdnConnect to %d.%d.%d.%d (node 0x40)\n", host_ip[0], host_ip[1], host_ip[2], host_ip[3]);
}

void yuzu_send_disconnect(const uint8_t host_ip[4], const uint8_t node[YUZU_NODEINFO_SIZE]) {
    send_ldn_packet(LdnDisconnect, host_ip, 0, node, YUZU_NODEINFO_SIZE);
}

// ---- ProxyPacket: eden endpoint/protocol/broadcast/zstd(data)  <->  VPacket ----
static bool zstd_decompress(const uint8_t *in, uint32_t in_len, uint8_t **out, uint32_t *out_len, const char **err) {
    if (err) *err = NULL;
    size_t cap = ZSTD_getFrameContentSize(in, in_len);
    if (cap == ZSTD_CONTENTSIZE_ERROR || cap == ZSTD_CONTENTSIZE_UNKNOWN) {
        if (err) *err = "content-size unknown/error";
        return false;
    }
    uint8_t *buf = (uint8_t *)malloc(cap ? cap : MAX_PAYLOAD);
    if (!buf) { if (err) *err = "malloc"; return false; }
    size_t n = ZSTD_decompress(buf, cap ? cap : MAX_PAYLOAD, in, in_len);
    if (ZSTD_isError(n)) { free(buf); if (err) *err = ZSTD_getErrorName(n); return false; }
    *out = buf; *out_len = (uint32_t)n;
    return true;
}

static bool zstd_compress(const uint8_t *in, uint32_t in_len, uint8_t **out, uint32_t *out_len) {
    size_t cap = ZSTD_compressBound(in_len);
    uint8_t *buf = (uint8_t *)malloc(cap);
    if (!buf) return false;
    size_t n = ZSTD_compress(buf, cap, in, in_len, ZSTD_LEVEL);
    if (ZSTD_isError(n)) { free(buf); return false; }
    *out = buf; *out_len = (uint32_t)n;
    return true;
}

// Parse an IdProxyPacket payload (after the type byte), zstd-decompress it and hand the virtual packet to the
// native stack. Shared by the client ENet channel (handle_proxy) and the host ENet server (stage C local
// delivery). tag labels the caller in diagnostics. Returns true when delivered to the local stack.
static bool proxy_parse_deliver(const uint8_t *data, uint32_t len, const char *tag) {
    YPacket p; yp_init(&p); yp_bytes(&p, data, len);
    // local endpoint
    uint8_t lfam = yp_r8(&p); (void)lfam;
    uint8_t lip[4]; yp_rbytes(&p, lip, 4);
    uint16_t lport = yp_r16(&p);
    // remote endpoint
    uint8_t rfam = yp_r8(&p); (void)rfam;
    uint8_t rip[4]; yp_rbytes(&p, rip, 4);
    uint16_t rport = yp_r16(&p);
    uint8_t proto = yp_r8(&p);
    uint8_t bcast = yp_r8(&p); (void)bcast;
    uint32_t blob_len = yp_r32(&p);
    if (!yp_ok(&p) || blob_len > len) {
        static int bad_hdr = 0;
        if (++bad_hdr <= 8) LOG("[%s] proxy bad header len=%u blob_len=%u\n", tag, len, blob_len);
        yp_free(&p); return false;
    }
    uint8_t *blob = (uint8_t *)malloc(blob_len);
    if (!blob) { yp_free(&p); return false; }
    yp_rbytes(&p, blob, blob_len);
    yp_free(&p);

    uint8_t *plain = NULL; uint32_t plain_len = 0; const char *zerr = NULL;
    if (!zstd_decompress(blob, blob_len, &plain, &plain_len, &zerr)) {
        static int bad_z = 0;
        if (++bad_z <= 8)
            LOG("[%s] proxy decompress failed blob_len=%u err=%s\n", tag, blob_len, zerr ? zerr : "?");
        free(blob); return false;
    }
    free(blob);

    uint8_t mhgu_lip[4], mhgu_rip[4];
    eden_to_mhgu_ip(lip, mhgu_lip);
    eden_to_mhgu_ip(rip, mhgu_rip);

    static int proxy_rx = 0;
    if (++proxy_rx <= 5 || proxy_rx % 40 == 0) {
        char hex[400]; int hx = 0;
        uint32_t hn = plain_len < 128 ? plain_len : 128;
        for (uint32_t i = 0; i < hn; i++) hx += snprintf(hex + hx, sizeof hex - hx, "%02x ", ((uint8_t *)plain)[i]);
        LOG("[%s] recv ProxyPacket #%d %u.%u.%u.%u:%u -> %u.%u.%u.%u:%u proto=%u plain=%u body(%u): %s\n",
            tag, proxy_rx, lip[0], lip[1], lip[2], lip[3], lport, rip[0], rip[1], rip[2], rip[3], rport, proto, plain_len, hn, hex);
    }

    VPacket vp;
    vp.src_ip = ip4_to_u32(mhgu_lip);
    vp.src_port = lport;
    vp.dst_ip = ip4_to_u32(mhgu_rip);
    vp.dst_port = rport;
    vp.proto = proto == ProtoTCP ? VPROTO_TCP : VPROTO_UDP;
    vp.kind = VTCP_DATA;
    vp.pad = 0;

    ldn_yuzu_deliver(&vp, plain, plain_len);
    free(plain);
    return true;
}

static void handle_proxy(uint8_t *data, uint32_t len) {
    proxy_parse_deliver(data, len, "yuzu");
}

void yuzu_send_packet(const VPacket *vp, const void *data, uint32_t len) {
    if (!yuzu_active()) {
        // Host mode: the native AP stack tries to send a game packet but there is no client channel yet.
        // Count and log the target so the next log can tell whether outbound frames are even attempted.
        if (yuzu_hosting()) {
            static int host_tx = 0;
            if (++host_tx <= 8 || host_tx % 40 == 0) {
                uint8_t ml[4], mr[4];
                u32_to_ip4(vp->src_ip, ml); u32_to_ip4(vp->dst_ip, mr);
                LOG("[host] native outbound ProxyPacket #%u %u.%u.%u.%u:%u -> %u.%u.%u.%u:%u len=%u (relay pending)\n",
                    host_tx, ml[0], ml[1], ml[2], ml[3], vp->src_port, mr[0], mr[1], mr[2], mr[3], vp->dst_port, len);
            }
        } else {
            // A024: not hosting either — record the gate state so a dropped outbound frame can be told apart
            // from "the game never called send".
            static int drop_tx = 0;
            if (++drop_tx <= 8 || drop_tx % 40 == 0)
                LOG("[yuzu] outbound ProxyPacket dropped: inactive state=%d server=%p hosting=%d len=%u\n",
                    Y.state, (void *)Y.server, yuzu_hosting(), len);
        }
        return;
    }
    static int proxy_tx = 0;
    uint8_t e_lip[4], e_rip[4];
    uint8_t mlip[4], mrip[4];
    u32_to_ip4(vp->src_ip, mlip);
    u32_to_ip4(vp->dst_ip, mrip);
    mhgu_to_eden_ip(mlip, e_lip);
    mhgu_to_eden_ip(mrip, e_rip);
    // Broadcast flag: the room server relays bcast=1 to every other member; bcast=0 is routed unicast by
    // remote fake IP. A frame aimed at a subnet/limited broadcast address (.255 / 255.255.255.255) has no
    // matching member, so a hardcoded 0 made the server drop every broadcast data frame.
    uint8_t bcast = (vp->dst_ip == ldn_broadcast_ip() || vp->dst_ip == 0xFFFFFFFFu) ? 1 : 0;

    uint8_t *z = NULL; uint32_t zlen = 0;
    if (!zstd_compress((const uint8_t *)data, len, &z, &zlen)) return;

    YPacket p; yp_init(&p);
    yp_w8(&p, IdProxyPacket);
    // local endpoint
    yp_w8(&p, DomainINET); yp_ip4(&p, e_lip); yp_w16(&p, vp->src_port);
    // remote endpoint
    yp_w8(&p, DomainINET); yp_ip4(&p, e_rip); yp_w16(&p, vp->dst_port);
    yp_w8(&p, vp->proto == VPROTO_TCP ? ProtoTCP : ProtoUDP);
    yp_w8(&p, bcast);
    yp_w32(&p, zlen);
    yp_bytes(&p, z, zlen);
    free(z);
    send_raw(&p);
    yp_free(&p);
}

// ---- LdnPacket: control-plane NetworkInfo / node info ----
static const char *ldn_name(int t) {
    switch (t) {
    case LdnScan: return "Scan"; case LdnScanResp: return "ScanResp"; case LdnConnect: return "Connect";
    case LdnSyncNetwork: return "SyncNetwork"; case LdnDisconnect: return "Disconnect"; case LdnDestroyNetwork: return "DestroyNetwork";
    default: return "?";
    }
}
static void handle_ldn(const uint8_t *data, uint32_t len) {
    YPacket p; yp_init(&p); yp_bytes(&p, data, len);
    uint8_t type = yp_r8(&p);
    uint8_t lip[4]; yp_rbytes(&p, lip, 4);
    uint8_t rip[4]; yp_rbytes(&p, rip, 4);
    uint8_t bcast = yp_r8(&p); (void)bcast;
    uint32_t blob_len = yp_r32(&p);
    if (!yp_ok(&p) || blob_len > len) { yp_free(&p); return; }
    uint8_t *blob = (uint8_t *)malloc(blob_len);
    if (!blob) { yp_free(&p); return; }
    yp_rbytes(&p, blob, blob_len);
    yp_free(&p);

    switch (type) {
    case LdnScanResp:
    case LdnSyncNetwork: {
        // blob = NetworkInfo (0x480). Cache it as a discoverable remote network; the native side adopts it only
        // after the player picks it in Scan and Connect. (An already-connected station's SyncNetwork refresh is a
        // later pass.)
        if (blob_len == 0x480) {
            // Direct-join attribution: a foreign/fake AP sharing the relay must neither enter the scan cache nor
            // reapply over our connected station table. Lobby joins never set attr_set, so this is inert there.
            if (attr_mismatch(blob)) {
                static int mm_dump = 0;
                if (++mm_dump <= 12)
                    LOG("[yuzu] attr mismatch: drop foreign %s lip=%d.%d.%d.%d bssid=%02x:%02x:%02x:%02x:%02x:%02x\n",
                        ldn_name(type), lip[0], lip[1], lip[2], lip[3],
                        blob[NETINFO_BSSID], blob[NETINFO_BSSID+1], blob[NETINFO_BSSID+2],
                        blob[NETINFO_BSSID+3], blob[NETINFO_BSSID+4], blob[NETINFO_BSSID+5]);
                break;
            }
            nets_upsert(lip, blob);
            static int ni_dump = 0;
            if (++ni_dump <= 6) ldn_yuzu_log_netinfo(blob, blob_len, type == LdnSyncNetwork ? "SyncNetwork" : "ScanResp");
            // Standard OnSyncNetwork always overwrites network_info; a station that has already connected must
            // refresh its local table from the host's latest snapshot (new member join/leave), not keep the stale
            // connect-time copy. Hosting keeps its own local AP table untouched.
            if (ldn_net_up() && !ldn_hosting()) {
                LOG("[yuzu] reapplying %s snapshot to local station table\n", ldn_name(type));
                ldn_yuzu_info(blob, blob_len);
            }
        } else LOG("[yuzu]   SyncNetwork blob size mismatch: %u (want 0x480)\n", blob_len);
        break;
    }
    case LdnConnect:
        // blob = NodeInfo (0x40): register the remote player on the native node table.
        if (blob_len == 0x40) {
            ldn_yuzu_add_node(blob, blob_len);
            // Host: echo the refreshed AP snapshot back to the joining member so its station table updates
            // immediately (eden UpdateNodes pushes SyncNetwork after accepting a Connect), instead of waiting
            // for the 2 s periodic publish. Only fires when we are a local AP (ldn_yuzu_local_ap guards state).
            uint8_t snap[YUZU_NETINFO_SIZE];
            if (ldn_yuzu_local_ap(snap, sizeof snap))
                send_ldn_packet(LdnSyncNetwork, lip, 0, snap, sizeof snap);
        } else LOG("[yuzu]   Connect blob size mismatch: %u (want 0x40)\n", blob_len);
        break;
    case LdnDisconnect:
        // blob = NodeInfo (0x40): drop that remote node; the network itself stays up.
        if (blob_len == 0x40) ldn_yuzu_remove_node(blob, blob_len);
        else LOG("[yuzu]   Disconnect blob size mismatch: %u (want 0x40)\n", blob_len);
        break;
    case LdnDestroyNetwork:
        ldn_yuzu_down();
        break;
    case LdnScan: {
        // We are the AP: answer the scanner with our local NetworkInfo so it can list our room.
        uint8_t snap[YUZU_NETINFO_SIZE];
        if (ldn_yuzu_local_ap(snap, sizeof snap)) {
            send_ldn_packet(LdnScanResp, lip, 0, snap, sizeof snap);
            LOG("[yuzu] answered LdnScan from %d.%d.%d.%d (local AP, %u/%u nodes)\n",
                lip[0], lip[1], lip[2], lip[3], snap[0x67], snap[0x66]);
        }
        break;
    }
    default:
        break;
    }
    free(blob);
}

// ---- RoomInformation ----
static void handle_room_info(uint8_t *data, uint32_t len) {
    YPacket p; yp_init(&p); yp_bytes(&p, data, len);
    YuzuRoomInfo ri; memset(&ri, 0, sizeof ri);
    yp_rstr(&p, ri.name, sizeof ri.name);
    yp_rstr(&p, ri.description, sizeof ri.description);
    ri.member_slots = yp_r32(&p);
    ri.port = yp_r16(&p);
    yp_rstr(&p, ri.preferred_game, sizeof ri.preferred_game);
    yp_rstr(&p, ri.host_username, sizeof ri.host_username);
    uint32_t n = yp_r32(&p);
    if (!yp_ok(&p) || n > 254) { yp_free(&p); return; }
    ri.n_members = (int)n;
    for (uint32_t i = 0; i < n; i++) {
        YuzuMember *m = &ri.members[i];
        yp_rstr(&p, m->nickname, sizeof m->nickname);
        yp_rbytes(&p, m->fake_ip, 4);
        yp_rstr(&p, m->game_name, sizeof m->game_name);
        m->game_id = yp_r64(&p);
        yp_rstr(&p, m->game_version, sizeof m->game_version);
        yp_rstr(&p, m->username, sizeof m->username);
        yp_rstr(&p, m->display_name, sizeof m->display_name);
        yp_rstr(&p, m->avatar_url, sizeof m->avatar_url);
    }
    if (yp_ok(&p)) {
        for (uint32_t i = 0; i < n; i++) {
            const YuzuMember *m = &ri.members[i];
            LOG("[yuzu]   member[%u] %.32s ip=%d.%d.%d.%d game=%.32s id=%016llx ver=%.32s\n", i, m->nickname,
                m->fake_ip[0], m->fake_ip[1], m->fake_ip[2], m->fake_ip[3], m->game_name,
                (unsigned long long)m->game_id, m->game_version);
        }
        pthread_mutex_lock(&Y.mu);
        Y.room = ri;
        pthread_mutex_unlock(&Y.mu);
    }
    yp_free(&p);
}

static void set_error(int e) {
    LOG("[yuzu] error state: %d (%s)\n", e, err_text(e));
    pthread_mutex_lock(&Y.mu);
    // Keep the first concrete error: a later transport DISCONNECT must not overwrite a collision / password
    // rejection that already identified the real cause. JoinSuccess and leave() reset Y.err to NONE explicitly.
    bool dropped = e == YERR_LOST && Y.state == YUZU_JOINED && Y.running;
    if (Y.err == YERR_NONE) Y.err = e;
    Y.state = YUZU_ERROR;
    if (dropped) {
        Y.state = YUZU_IDLE;
        Y.running = false;
        memset(&Y.room, 0, sizeof Y.room);
        nets_n = 0;
    }
    pthread_mutex_unlock(&Y.mu);
    if (dropped) overlay_notice("连接中断", "您已掉出服务器房间，请检查网络");
}

static void on_received(ENetPacket *ep) {
    if (ep->dataLength == 0) return;
    uint8_t type = ep->data[0];
    uint8_t *rest = ep->data + 1;
    uint32_t rest_len = (uint32_t)ep->dataLength - 1;
    if (type != IdProxyPacket && type != IdLdnPacket)
        LOG("[yuzu] recv frame %u (%u bytes)\n", type, rest_len);

    switch (type) {
    case IdJoinSuccess:
    case IdJoinSuccessAsMod:
        if (rest_len >= 4) memcpy(Y.my_ip, rest, 4);
        LOG("[yuzu] joined room (my_ip=%d.%d.%d.%d)\n", rest[0], rest[1], rest[2], rest[3]);
        pthread_mutex_lock(&Y.mu);
        Y.state = YUZU_JOINED; Y.err = YERR_NONE;
        Y.joined_ns = plat_now_ns(); Y.scan_tries = 0;
        pthread_mutex_unlock(&Y.mu);
        break;
    case IdRoomInformation: handle_room_info(rest, rest_len); break;
    case IdProxyPacket: handle_proxy(rest, rest_len); break;
    case IdLdnPacket: handle_ldn(rest, rest_len); break;
    case IdNameCollision: {
        pthread_mutex_lock(&Y.mu);
        Y.collision_ns = plat_now_ns();
        SDL_strlcpy(Y.collision_host, Y.last_host, sizeof Y.collision_host);
        Y.collision_port = Y.last_port;
        pthread_mutex_unlock(&Y.mu);
        set_error(YERR_NAME_COLLISION);
        break;
    }
    case IdIpCollision: set_error(YERR_IP_COLLISION); break;
    case IdVersionMismatch: set_error(YERR_WRONG_VERSION); break;
    case IdWrongPassword: set_error(YERR_WRONG_PASSWORD); break;
    case IdRoomIsFull: set_error(YERR_ROOM_FULL); break;
    case IdHostKicked: set_error(YERR_KICKED); break;
    case IdHostBanned: set_error(YERR_HOST_BANNED); break;
    case IdCloseRoom: set_error(YERR_LOST); break;
    case IdStatusMessage: break;  // room chat/status text: ignored by the game backend
    default: break;
    }
}

// Graceful disconnect run on room_thread right before it exits (mirrors eden room_member.cpp Disconnect()
// inside the loop thread on exit): send disconnect, drain a bounded window for the peer's DISCONNECT,
// force-reset if it never answers. The UI thread only joins this thread and then destroys the host.
static void room_graceful_shutdown(void) {
    ENetPeer *peer = Y.server;
    ENetHost *host = Y.client;
    if (peer && host) {
        enet_peer_disconnect(peer, 0);
        ENetEvent ev;
        int waited = 0;
        while (waited < LEAVE_DRAIN_MS) {
            if (enet_host_service(host, &ev, 100) > 0 && ev.type == ENET_EVENT_TYPE_DISCONNECT) break;
            waited += 100;
        }
        if (peer->state != ENET_PEER_STATE_DISCONNECTED) enet_peer_reset(peer);
    }
}

static void *room_thread(void *arg) {
    (void)arg;
    ENetEvent ev;
    while (Y.running) {
        int net = enet_host_service(Y.client, &ev, SERVICE_TIMEOUT_MS);
        maybe_probe_scan();
        maybe_publish_ap();
        if (net > 0) {
            switch (ev.type) {
            case ENET_EVENT_TYPE_RECEIVE:
                on_received(ev.packet);
                enet_packet_destroy(ev.packet);
                break;
            case ENET_EVENT_TYPE_DISCONNECT: {
                pthread_mutex_lock(&Y.mu);
                bool was_joined = (Y.state == YUZU_JOINED);
                pthread_mutex_unlock(&Y.mu);
                char ip[40] = {0};
                uint32_t rtt = ev.peer ? ev.peer->roundTripTime : 0;
                if (ev.peer) enet_address_get_host_ip(&ev.peer->address, ip, sizeof ip);
                LOG("[yuzu] disconnect peer=%s rtt=%u state=%d err=%d\n", ip, rtt, Y.state, Y.err);
                // Mirror eden room_member.cpp: only a peer that had joined counts as LostConnection. A drop during
                // join must not overwrite an already-recorded rejection (collision / password / version).
                if (Y.server == ev.peer && was_joined) set_error(YERR_LOST);
                enet_peer_disconnect(ev.peer, 0);
                break;
            }
            default: break;
            }
        }
        if (net < 0 && Y.running) {
            set_error(yuzu_state() == YUZU_JOINED ? YERR_LOST : YERR_CANT_CONNECT);
            Y.running = false;
        }
        if (Y.running) send_drain();
    }
    room_graceful_shutdown();
    return NULL;
}

// Background handshake thread: create the ENet host, resolve/connect, and wait for CONNECT off the UI thread.
// On success it hands host/peer over to room_thread; on failure (or a cancel during connect) it tears itself
// down and records CANT_CONNECT. The UI thread only starts this thread and returns; state flips to JOINING.
static void *conn_thread(void *arg) {
    (void)arg;

    Y.client = enet_host_create(NULL, 1, NUM_CHANNELS, 0, 0);
    if (!Y.client) {
        LOG("[yuzu] enet_host_create failed\n");
        set_error(YERR_CANT_CONNECT);
        goto conn_done;
    }

    ENetAddress addr;
    if (enet_address_set_host(&addr, Y.last_host) != 0) {
        LOG("[yuzu] cannot resolve host %s\n", Y.last_host);
        enet_host_destroy(Y.client); Y.client = NULL;
        set_error(YERR_CANT_CONNECT);
        goto conn_done;
    }
    addr.port = Y.last_port;

    Y.server = enet_host_connect(Y.client, &addr, NUM_CHANNELS, 0);
    if (!Y.server) {
        LOG("[yuzu] enet_host_connect failed\n");
        enet_host_destroy(Y.client); Y.client = NULL;
        set_error(YERR_CANT_CONNECT);
        goto conn_done;
    }

    ENetEvent ev;
    if (enet_host_service(Y.client, &ev, CONNECT_TIMEOUT_MS) <= 0 || ev.type != ENET_EVENT_TYPE_CONNECT) {
        LOG("[yuzu] ENet connect timeout / rejected after %d ms\n", CONNECT_TIMEOUT_MS);
        enet_peer_disconnect(Y.server, 0);
        enet_host_destroy(Y.client);
        Y.client = NULL; Y.server = NULL;
        set_error(YERR_CANT_CONNECT);
        goto conn_done;
    }

    // The blocking service just returned; if the user left during the wait, tear down without starting room_thread.
    if (!Y.conn_running) {
        LOG("[yuzu] handshake cancelled by leave; tearing down\n");
        enet_peer_disconnect(Y.server, 0);
        enet_host_destroy(Y.client);
        Y.client = NULL; Y.server = NULL;
        goto conn_done;
    }

    LOG("[yuzu] ENet connected, starting room thread\n");
    nets_clear();
    pthread_mutex_lock(&Y.mu);
    Y.state = YUZU_JOINING; Y.err = YERR_NONE; Y.running = true;
    pthread_mutex_unlock(&Y.mu);

    if (pthread_create(&Y.th, NULL, room_thread, NULL) != 0) {
        LOG("[yuzu] room_thread create failed\n");
        Y.running = false;
        enet_peer_disconnect(Y.server, 0);
        enet_host_destroy(Y.client);
        Y.client = NULL; Y.server = NULL;
        set_error(YERR_CANT_CONNECT);
        goto conn_done;
    }
    Y.has_thread = true;
    send_join_request();
    send_game_info();

conn_done:
    Y.conn_has_thread = false;
    return NULL;
}

bool yuzu_join(const char *host, uint16_t port, const char *nick, const char *password, const char *token, bool direct) {
    if (network_backend() != 0) return false;

    yuzu_init();
    yuzu_leave();
    if (!host || !host[0]) return false;

    // Reject an empty/illegal nickname up front; never fall back to a shared "Player" name that collides.
    if (!nick || !nick[0] || !nick_valid(nick)) {
        LOG("[yuzu] invalid nickname '%s': need 4-20 chars, letters/digits/space/./_/-\n", nick ? nick : "");
        set_error(YERR_BAD_NICK);
        return false;
    }

    uint16_t eff_port = port ? port : 24872;
    // Collision backoff: a just-rejected name still occupies the old slot for a short while; do not hammer the
    // same room. Other rooms may still be tried.
    uint64_t now = plat_now_ns();
    if (Y.collision_ns && now - Y.collision_ns < NAME_COLLISION_BACKOFF_NS &&
        !strncmp(host, Y.collision_host, sizeof Y.collision_host) && eff_port == Y.collision_port) {
        LOG("[yuzu] collision backoff: %s:%u retried within %d s; refusing\n", host, eff_port,
            (int)(NAME_COLLISION_BACKOFF_NS / 1000000000ull));
        set_error(YERR_NAME_COLLISION);
        return false;
    }

    LOG("[yuzu] join %s:%u nick=%s pwd_len=%zu token_len=%zu\n", host, eff_port,
        nick, password ? strlen(password) : 0, token ? strlen(token) : 0);

    strncpy(Y.nick, nick, sizeof Y.nick - 1);
    strncpy(Y.password, password ? password : "", sizeof Y.password - 1);
    strncpy(Y.token, token ? token : "", sizeof Y.token - 1);
    Y.direct_join = direct;
    // Remember this room for a possible rejoin after a background drop (F: rejoin on resume).
    SDL_strlcpy(Y.last_host, host, sizeof Y.last_host);
    Y.last_port = eff_port;
    SDL_strlcpy(Y.last_password, password ? password : "", sizeof Y.last_password);
    SDL_strlcpy(Y.last_token, token ? token : "", sizeof Y.last_token);
    Y.last_direct = direct;

    pthread_mutex_lock(&Y.mu);
    Y.state = YUZU_JOINING; Y.err = YERR_NONE;
    pthread_mutex_unlock(&Y.mu);

    Y.conn_running = true;
    if (pthread_create(&Y.conn_th, NULL, conn_thread, NULL) != 0) {
        LOG("[yuzu] conn_thread create failed\n");
        Y.conn_running = false;
        set_error(YERR_CANT_CONNECT);
        return false;
    }
    Y.conn_has_thread = true;
    return true;
}

void yuzu_leave(void) {
    // Stop the handshake thread first if it is still connecting; on cancel it tears down its own host/peer.
    Y.conn_running = false;
    if (Y.conn_has_thread) { pthread_join(Y.conn_th, NULL); Y.conn_has_thread = false; }

    Y.running = false;
    if (Y.has_thread) { pthread_join(Y.th, NULL); Y.has_thread = false; }

    // Drop any packets still pending in the send queue; room_thread is already joined, so no ENet touch races.
    pthread_mutex_lock(&Y.send_mu);
    for (int i = 0; i < Y.send_n; i++) free(Y.send_q[i].data);
    free(Y.send_q);
    Y.send_q = NULL; Y.send_n = 0; Y.send_cap = 0;
    pthread_mutex_unlock(&Y.send_mu);

    // The peer's graceful disconnect/reset already ran inside room_thread (room_graceful_shutdown); after the
    // network thread is joined, only the host remains to be destroyed here.
    Y.server = NULL;
    ENetHost *host = Y.client;
    if (host) { enet_host_destroy(host); Y.client = NULL; }

    pthread_mutex_lock(&Y.mu);
    Y.state = YUZU_IDLE; Y.err = YERR_NONE;
    Y.joined_ns = 0; Y.scan_tries = 0;
    Y.direct_join = false;
    Y.attr_set = false;
    memset(Y.join_session, 0, sizeof Y.join_session);
    memset(Y.join_bssid, 0, sizeof Y.join_bssid);
    memset(&Y.room, 0, sizeof Y.room);
    nets_n = 0;
    for (int i = 0; i < YUZU_MAX_NETS; i++) nets[i].used = false;
    pthread_mutex_unlock(&Y.mu);
}

// F: the app was backgrounded; if the previous room dropped meanwhile (transport-level only), rejoin it on
// resume. Collision / password / version rejections are NOT retried automatically.
void yuzu_on_resumed(void) {
    pthread_mutex_lock(&Y.mu);
    bool should = (Y.state == YUZU_ERROR &&
                   (Y.err == YERR_LOST || Y.err == YERR_CANT_CONNECT) &&
                   Y.last_host[0]);
    char host[64] = {0}, pw[65] = {0}, tok[128] = {0}, nick[33] = {0};
    uint16_t port = 0;
    bool ld = false;
    if (should) {
        SDL_strlcpy(host, Y.last_host, sizeof host);
        port = Y.last_port;
        SDL_strlcpy(pw, Y.last_password, sizeof pw);
        SDL_strlcpy(tok, Y.last_token, sizeof tok);
        SDL_strlcpy(nick, Y.nick, sizeof nick);
        ld = Y.last_direct;
    }
    pthread_mutex_unlock(&Y.mu);
    if (should) {
        LOG("[yuzu] resumed after a drop: rejoining %s:%u\n", host, port);
        yuzu_join(host, port, nick, pw, tok, ld);
    }
}

// ---- HTTP lobby (Java HttpBridge.httpGet) ----
static _Atomic int lobby_state_cache;
static char lobby_json[256 * 1024];

int yuzu_lobby_state(void) { return lobby_state_cache; }
int yuzu_lobby_count(void) { return Y.lobby_n; }
bool yuzu_lobby_entry(int i, YuzuLobbyEntry *out) {
    if (i < 0 || i >= Y.lobby_n || !out) return false;
    pthread_mutex_lock(&Y.mu);
    *out = Y.lobby[i];
    pthread_mutex_unlock(&Y.mu);
    return true;
}

// Minimal fixed-field JSON extraction over the cached lobby body. TODO: tighten against the live schema on device.
static const char *j_find(const char *json, const char *key) {
    char pat[80]; snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = strstr(json, pat);
    if (!p) return NULL;
    p += strlen(pat);
    while (*p == ' ' || *p == ':' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    return p;
}
static void j_str(const char *json, const char *key, char *out, size_t cap) {
    const char *p = j_find(json, key);
    out[0] = '\0';
    if (!p || *p != '"') return;
    p++;
    size_t n = 0;
    while (*p && *p != '"' && n + 1 < cap) { out[n++] = *p++; }
    out[n] = '\0';
}
static uint64_t j_num(const char *json, const char *key, uint64_t def) {
    const char *p = j_find(json, key);
    if (!p || !isdigit((unsigned char)*p)) return def;
    return strtoull(p, NULL, 10);
}
static bool j_bool(const char *json, const char *key, bool def) {
    const char *p = j_find(json, key);
    if (!p) return def;
    return p[0] == 't' || p[0] == '1';
}

// Count player objects inside the room's players[] array (bracket depth aware).
static int j_count_players(const char *obj, int obj_len) {
    const char *p = strstr(obj, "\"players\"");
    if (!p) return 0;
    const char *br = strchr(p, '[');
    if (!br) return 0;
    int depth = 0, count = 0; bool in_arr = false;
    for (const char *q = br; *q && q < obj + obj_len; q++) {
        if (*q == '[') { in_arr = true; depth++; }
        else if (*q == ']') { depth--; if (depth <= 0) break; }
        else if (*q == '{' && in_arr) count++;
    }
    return count;
}

// Persisted TCP-probe ms per room, keyed "address:port" (externalGuid/id come back empty from this lobby).
// Saved after a probe round; restored on parse so a panel reopen keeps the saved ordering and latency values.
#define PING_FILE "yuzu_ping.ini"

static void ping_key(const YuzuLobbyEntry *e, char *buf, size_t size) {
    snprintf(buf, size, "%s:%u", e->address, e->port ? e->port : 24872);
}

static void ping_load(void) {
    FILE *f = fopen(PING_FILE, "r");
    if (!f) return;
    char line[160];
    while (fgets(line, sizeof line, f)) {
        char *nl = strpbrk(line, "\r\n");
        if (nl) *nl = '\0';
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        int ms = atoi(eq + 1);
        for (int i = 0; i < Y.lobby_n; i++) {
            char kb[96]; ping_key(&Y.lobby[i], kb, sizeof kb);
            if (strcmp(kb, line) == 0) { Y.lobby[i].ping_ms = ms; break; }
        }
    }
    fclose(f);
}

static void ping_save(void) {
    FILE *f = fopen(PING_FILE, "w");
    if (!f) return;
    for (int i = 0; i < Y.lobby_n; i++) {
        if (Y.lobby[i].ping_ms < -1) continue;  // -1: not probed this round, skip persisting
        char kb[96]; ping_key(&Y.lobby[i], kb, sizeof kb);
        fprintf(f, "%s=%d\n", kb, Y.lobby[i].ping_ms);
    }
    fclose(f);
}

// Parse the lobby array under "rooms"; each room object is split by brace depth so nested players[] braces don't cut it.
static void parse_lobby(const char *json) {
    pthread_mutex_lock(&Y.mu);
    Y.lobby_n = 0;
    const char *rooms_key = strstr(json, "\"rooms\"");
    const char *arr = rooms_key ? strchr(rooms_key, '[') : strchr(json, '[');
    if (!arr) { pthread_mutex_unlock(&Y.mu); return; }
    const char *p = arr + 1;
    while (Y.lobby_n < YUZU_LOBBY_MAX) {
        const char *ob = strchr(p, '{');
        if (!ob) break;
        int depth = 0; const char *ce = NULL;
        for (const char *q = ob; *q; q++) {
            if (*q == '{') depth++;
            else if (*q == '}') { depth--; if (depth == 0) { ce = q; break; } }
        }
        if (!ce) break;
        int len = (int)(ce - ob);
        char obj[2048];
        if (len > (int)sizeof obj - 1) len = (int)sizeof obj - 1;
        memcpy(obj, ob, len); obj[len] = '\0';

        YuzuLobbyEntry *e = &Y.lobby[Y.lobby_n];
        memset(e, 0, sizeof *e);
        j_str(obj, "address", e->address, sizeof e->address);
        e->port = (uint16_t)j_num(obj, "port", 24872);
        j_str(obj, "name", e->name, sizeof e->name);
        j_str(obj, "description", e->description, sizeof e->description);
        j_str(obj, "owner", e->owner, sizeof e->owner);
        j_str(obj, "preferredGameName", e->game_name, sizeof e->game_name);
        e->game_id = j_num(obj, "preferredGameId", 0);
        e->max_players = (uint32_t)j_num(obj, "maxPlayers", 16);
        e->net_version = (uint32_t)j_num(obj, "netVersion", 1);
        e->has_password = j_bool(obj, "hasPassword", false);
        j_str(obj, "externalGuid", e->external_guid, sizeof e->external_guid);
        e->count = j_count_players(obj, len);
        e->ping_ms = -1;  // not probed yet
        e->region = yuzu_region(e->name);
        Y.lobby_n++;
        p = ce + 1;
    }
    ping_load();  // restore last saved per-room latency (keyed address:port)
    LOG("[lobby] parsed %d rooms (cap %d)\n", Y.lobby_n, YUZU_LOBBY_MAX);
    pthread_mutex_unlock(&Y.mu);
}

// JNI bridge: com.mhgu.xth.HttpBridge.httpGet/httpPost/httpDelete
static jclass http_cls; static jmethodID m_http_get, m_http_post, m_http_delete;

static jclass http_find(JNIEnv *env) {
    jobject act = (jobject)SDL_GetAndroidActivity();
    if (!act || (*env)->ExceptionCheck(env)) return NULL;
    jmethodID gl = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, act), "getClassLoader", "()Ljava/lang/ClassLoader;");
    if (!gl) return NULL;
    jobject loader = (*env)->CallObjectMethod(env, act, gl);
    if (!loader || (*env)->ExceptionCheck(env)) return NULL;
    jmethodID load = (*env)->GetMethodID(env, (*env)->GetObjectClass(env, loader), "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    jstring name = (*env)->NewStringUTF(env, "com.mhgu.xth.HttpBridge");
    jclass c = (jclass)(*env)->CallObjectMethod(env, loader, load, name);
    return (*env)->ExceptionCheck(env) ? NULL : c;
}

// Resolve all three static method ids once, under the cached global class ref.
static void http_resolve(JNIEnv *env) {
    if (http_cls) return;
    jclass c = http_find(env);
    if (!c) { (*env)->ExceptionClear(env); return; }
    m_http_get = (*env)->GetStaticMethodID(env, c, "httpGet", "(Ljava/lang/String;)Ljava/lang/String;");
    m_http_post = (*env)->GetStaticMethodID(env, c, "httpPost", "(Ljava/lang/String;Ljava/lang/String;)Ljava/lang/String;");
    m_http_delete = (*env)->GetStaticMethodID(env, c, "httpDelete", "(Ljava/lang/String;)Z");
    if (m_http_get || m_http_post || m_http_delete) http_cls = (jclass)(*env)->NewGlobalRef(env, c);
    (*env)->ExceptionClear(env);
}

static const char *http_get(const char *url) {
    lobby_json[0] = '\0';
    JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
    if (!env) { lobby_state_cache = HUB_UNREACHABLE; return NULL; }
    if ((*env)->PushLocalFrame(env, 16) < 0) { (*env)->ExceptionClear(env); return NULL; }
    http_resolve(env);
    const char *out = NULL;
    if (http_cls && m_http_get) {
        jstring ju = (*env)->NewStringUTF(env, url);
        jobject res = (*env)->CallStaticObjectMethod(env, http_cls, m_http_get, ju);
        if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
        else if (res) {
            const char *s = (*env)->GetStringUTFChars(env, (jstring)res, NULL);
            if (s) { strncpy(lobby_json, s, sizeof lobby_json - 1); lobby_json[sizeof lobby_json - 1] = '\0'; (*env)->ReleaseStringUTFChars(env, (jstring)res, s); out = lobby_json; }
        }
    }
    (*env)->PopLocalFrame(env, NULL);
    return out;
}

// POST a JSON body; response body cached in host_json (caller copies what it needs before the next call).
static char host_json[256 * 1024];
static const char *http_post(const char *url, const char *body) {
    host_json[0] = '\0';
    JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
    if (!env) return NULL;
    if ((*env)->PushLocalFrame(env, 16) < 0) { (*env)->ExceptionClear(env); return NULL; }
    http_resolve(env);
    const char *out = NULL;
    if (http_cls && m_http_post) {
        jstring ju = (*env)->NewStringUTF(env, url);
        jstring jb = body ? (*env)->NewStringUTF(env, body) : NULL;
        jobject res = (*env)->CallStaticObjectMethod(env, http_cls, m_http_post, ju, jb);
        if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
        else if (res) {
            const char *s = (*env)->GetStringUTFChars(env, (jstring)res, NULL);
            if (s) { strncpy(host_json, s, sizeof host_json - 1); host_json[sizeof host_json - 1] = '\0'; (*env)->ReleaseStringUTFChars(env, (jstring)res, s); out = host_json; }
        }
    }
    (*env)->PopLocalFrame(env, NULL);
    return out;
}

static bool http_delete(const char *url) {
    JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
    if (!env) return false;
    if ((*env)->PushLocalFrame(env, 16) < 0) { (*env)->ExceptionClear(env); return false; }
    http_resolve(env);
    bool ok = false;
    if (http_cls && m_http_delete) {
        jstring ju = (*env)->NewStringUTF(env, url);
        ok = (*env)->CallStaticBooleanMethod(env, http_cls, m_http_delete, ju) == JNI_TRUE;
        if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); ok = false; }
    }
    (*env)->PopLocalFrame(env, NULL);
    return ok;
}

// lobby URL passed in from the panel draft; g_config is the startup snapshot and does not track unsaved edits.
// Fallback matches eden's Settings::values.web_api_url default (anonymous GET /lobby, api-version 1).
#define DEFAULT_LOBBY_URL "https://api.ynet-fun.xyz"
static char lobby_url[256];

static void *lobby_thread(void *arg) {
    (void)arg;
    char url[256];
    pthread_mutex_lock(&Y.mu);
    strncpy(url, lobby_url, sizeof url - 1); url[sizeof url - 1] = '\0';
    pthread_mutex_unlock(&Y.mu);
    if (!url[0]) { lobby_state_cache = HUB_UNKNOWN; return NULL; }
    // eden authoritative request: host (trailing slash stripped) + path "/lobby".
    size_t ulen = strlen(url);
    while (ulen > 0 && url[ulen - 1] == '/') url[--ulen] = '\0';
    char full[280];
    if (!strstr(url, "/lobby")) {
        snprintf(full, sizeof full, "%s/lobby", url);
    } else {
        snprintf(full, sizeof full, "%s", url);
    }
    const char *body = http_get(full);
    if (body && (body[strspn(body, " \t\r\n")] == '[' ||
                 (strstr(body, "\"rooms\"") && strchr(strstr(body, "\"rooms\""), '[')))) {
        parse_lobby(body);
        lobby_state_cache = HUB_ONLINE;
    } else {
        LOG("[lobby] GET failed or returned an invalid room list\n");
        lobby_state_cache = HUB_UNREACHABLE;
    }
    return NULL;
}

void yuzu_lobby_refresh(const char *lobby_url_in) {
    yuzu_init();
    const char *use = (lobby_url_in && lobby_url_in[0]) ? lobby_url_in : DEFAULT_LOBBY_URL;
    if (!strcmp(use, "https://api.ynetfun.xyz") || !strcmp(use, "https://api.ynetfun.xyz/") ||
        !strcmp(use, "https://api.ynetfun.xyz/lobby")) use = DEFAULT_LOBBY_URL;
    pthread_mutex_lock(&Y.mu);
    if (lobby_state_cache == HUB_CHECKING) {
        pthread_mutex_unlock(&Y.mu);
        return;
    }
    strncpy(lobby_url, use, sizeof lobby_url - 1);
    lobby_url[sizeof lobby_url - 1] = '\0';
    Y.lobby_n = 0;
    lobby_state_cache = HUB_CHECKING;
    pthread_mutex_unlock(&Y.mu);
    pthread_t t;
    if (pthread_create(&t, NULL, lobby_thread, NULL) == 0) pthread_detach(t);
    else lobby_state_cache = HUB_UNREACHABLE;
}

// ---- host announcement: register our own room on the web hub, heartbeat players, delete on stop ----
// Stage A (control plane only): the ENet server that accepts members is added in stage B. The hub relays
// address:port for direct ENet connection; it does not relay game traffic.
#define HUB_HEARTBEAT_MS 15000
#define DEFAULT_ROOM_PORT 24872

static void json_escape(const char *in, char *out, size_t cap) {
    size_t o = 0;
    for (size_t i = 0; in[i] && o + 2 < cap; i++) {
        char c = in[i];
        if (c == '"' || c == '\\') { out[o++] = '\\'; out[o++] = c; }
        else if (c == '\n') { out[o++] = '\\'; out[o++] = 'n'; }
        else if (c == '\r') { /* drop */ }
        else out[o++] = c;
    }
    out[o] = '\0';
}

// players[] array: stage A reports only ourselves; stage B replaces this with the connected member table.
static void build_players(char *out, size_t cap) {
    char nick[33];
    json_escape(Y.nick, nick, sizeof nick);
    snprintf(out, cap, "[{\"nickname\":\"%s\",\"gameName\":\"%s\",\"gameId\":%llu}]", nick, MHGU_GAME_NAME,
             (unsigned long long)MHGU_TITLE_ID);
}

static void build_register_body(char *out, size_t cap) {
    char name[64], desc[128], players[512];
    json_escape(Y.host_name, name, sizeof name);
    json_escape(Y.host_description, desc, sizeof desc);
    build_players(players, sizeof players);
    snprintf(out, cap,
             "{\"port\":%u,\"name\":\"%s\",\"description\":\"%s\",\"preferredGameName\":\"%s\","
             "\"preferredGameId\":%llu,\"maxPlayers\":%u,\"netVersion\":1,\"hasPassword\":%s,\"players\":%s}",
             (unsigned)Y.host_port, name, desc, MHGU_GAME_NAME, (unsigned long long)MHGU_TITLE_ID,
             (unsigned)Y.host_max_players, Y.host_password[0] ? "true" : "false", players);
}

static void host_base_url(char *out, size_t cap) {
    pthread_mutex_lock(&Y.mu);
    strncpy(out, Y.host_lobby_url, cap - 1); out[cap - 1] = '\0';
    pthread_mutex_unlock(&Y.mu);
    size_t len = strlen(out);
    while (len > 0 && out[len - 1] == '/') out[--len] = '\0';
}

static void *host_announce_thread(void *arg) {
    (void)arg;
    char base[256];
    host_base_url(base, sizeof base);
    if (!base[0]) strncpy(base, DEFAULT_LOBBY_URL, sizeof base - 1);

    char reg_url[280];
    snprintf(reg_url, sizeof reg_url, "%s/lobby", base);

    while (Y.host_running) {
        pthread_mutex_lock(&Y.mu);
        bool need_register = !Y.host_room_id[0];
        pthread_mutex_unlock(&Y.mu);

        if (need_register) {
            char body[1024];
            build_register_body(body, sizeof body);
            const char *resp = http_post(reg_url, body);
            if (resp) {
                char id[65], addr[64];
                j_str(resp, "id", id, sizeof id);
                j_str(resp, "address", addr, sizeof addr);
                pthread_mutex_lock(&Y.mu);
                strncpy(Y.host_room_id, id, sizeof Y.host_room_id - 1); Y.host_room_id[sizeof Y.host_room_id - 1] = '\0';
                strncpy(Y.host_address, addr, sizeof Y.host_address - 1); Y.host_address[sizeof Y.host_address - 1] = '\0';
                pthread_mutex_unlock(&Y.mu);
                LOG("[host] registered room id=%s address=%s port=%u\n", Y.host_room_id, Y.host_address, Y.host_port);
            } else {
                LOG("[host] register POST failed; will retry\n");
            }
        } else {
            char upd_url[300], players[512], body[600];
            pthread_mutex_lock(&Y.mu);
            snprintf(upd_url, sizeof upd_url, "%s/lobby/%s", base, Y.host_room_id);
            pthread_mutex_unlock(&Y.mu);
            build_players(players, sizeof players);
            snprintf(body, sizeof body, "{\"players\":%s}", players);
            if (!http_post(upd_url, body)) {
                // 404/transient: drop the id and re-register on the next loop.
                pthread_mutex_lock(&Y.mu);
                Y.host_room_id[0] = '\0';
                pthread_mutex_unlock(&Y.mu);
                LOG("[host] heartbeat failed; will re-register\n");
            }
        }

        for (int i = 0; i < HUB_HEARTBEAT_MS / 200 && Y.host_running; i++) usleep(200000);
    }

    // Graceful shutdown: unregister the room so it does not linger in the lobby.
    char room_id[65], base2[256];
    pthread_mutex_lock(&Y.mu);
    strncpy(room_id, Y.host_room_id, sizeof room_id - 1); room_id[sizeof room_id - 1] = '\0';
    strncpy(base2, Y.host_lobby_url, sizeof base2 - 1); base2[sizeof base2 - 1] = '\0';
    pthread_mutex_unlock(&Y.mu);
    if (!base2[0]) strncpy(base2, DEFAULT_LOBBY_URL, sizeof base2 - 1);
    size_t b = strlen(base2);
    while (b > 0 && base2[b - 1] == '/') base2[--b] = '\0';
    if (room_id[0]) {
        char del_url[300];
        snprintf(del_url, sizeof del_url, "%s/lobby/%s", base2, room_id);
        bool ok = http_delete(del_url);
        LOG("[host] unregistered room id=%s (%s)\n", room_id, ok ? "ok" : "failed");
    }
    return NULL;
}

void yuzu_host_start(const char *nick, const char *name, const char *description, const char *password,
                     uint16_t port, uint32_t max_players, const char *lobby_url) {
    if(network_backend()!=0)return;
    yuzu_init();
    pthread_mutex_lock(&Y.mu);
    // A host session replaces any client session; tear down a joined room first.
    bool was_running = Y.running;
    pthread_mutex_unlock(&Y.mu);
    if (was_running) yuzu_leave();

    pthread_mutex_lock(&Y.mu);
    strncpy(Y.nick, nick && nick[0] ? nick : "Player", sizeof Y.nick - 1); Y.nick[sizeof Y.nick - 1] = '\0';
    strncpy(Y.host_name, name && name[0] ? name : "MHGU Room", sizeof Y.host_name - 1); Y.host_name[sizeof Y.host_name - 1] = '\0';
    strncpy(Y.host_description, description ? description : "", sizeof Y.host_description - 1); Y.host_description[sizeof Y.host_description - 1] = '\0';
    strncpy(Y.host_password, password ? password : "", sizeof Y.host_password - 1); Y.host_password[sizeof Y.host_password - 1] = '\0';
    Y.host_port = port ? port : DEFAULT_ROOM_PORT;
    Y.host_max_players = max_players ? max_players : 16;
    strncpy(Y.host_lobby_url, lobby_url && lobby_url[0] ? lobby_url : DEFAULT_LOBBY_URL, sizeof Y.host_lobby_url - 1);
    Y.host_lobby_url[sizeof Y.host_lobby_url - 1] = '\0';
    Y.host_room_id[0] = '\0';
    Y.host_address[0] = '\0';
    Y.host_running = true;
    Y.host_server = NULL;
    Y.host_server_has_thread = false;
    Y.host_server_running = false;
    memset(Y.host_members, 0, sizeof Y.host_members);
    Y.state = YUZU_HOSTING;
    Y.err = YERR_NONE;
    pthread_mutex_unlock(&Y.mu);

    // Bind the ENet server on the announced port so joining members can connect directly over ENet.
    ENetAddress addr;
    addr.host = ENET_HOST_ANY;
    addr.port = Y.host_port;
    Y.host_server = enet_host_create(&addr, (size_t)Y.host_max_players + 1, NUM_CHANNELS, 0, 0);
    if (!Y.host_server) {
        LOG("[host] enet_host_create bind :%u failed\n", Y.host_port);
    } else {
        Y.host_server_running = true;
        if (pthread_create(&Y.host_server_th, NULL, host_server_thread, NULL) == 0) {
            Y.host_server_has_thread = true;
        } else {
            Y.host_server_running = false;
            enet_host_destroy(Y.host_server);
            Y.host_server = NULL;
        }
    }

    if (pthread_create(&Y.host_th, NULL, host_announce_thread, NULL) == 0) {
        Y.host_has_thread = true;
    } else {
        pthread_mutex_lock(&Y.mu);
        Y.host_running = false;
        Y.state = YUZU_ERROR;
        Y.err = YERR_CANT_CONNECT;
        pthread_mutex_unlock(&Y.mu);
    }
    LOG("[host] start room '%s' port=%u max=%u pwd=%s server=%s\n", Y.host_name, Y.host_port, Y.host_max_players,
        Y.host_password[0] ? "yes" : "no", Y.host_server ? "up" : "down");
}

void yuzu_host_stop(void) {
    // Stop the ENet server first: drop incoming members, then the announce thread unregisters the room.
    pthread_mutex_lock(&Y.mu);
    Y.host_server_running = false;
    bool server_has = Y.host_server_has_thread;
    ENetHost *server = Y.host_server;
    pthread_mutex_unlock(&Y.mu);
    if (server_has) { pthread_join(Y.host_server_th, NULL); Y.host_server_has_thread = false; }
    if (server) { enet_host_destroy(server); Y.host_server = NULL; }

    pthread_mutex_lock(&Y.mu);
    Y.host_running = false;
    bool has = Y.host_has_thread;
    pthread_mutex_unlock(&Y.mu);
    if (has) { pthread_join(Y.host_th, NULL); Y.host_has_thread = false; }
    pthread_mutex_lock(&Y.mu);
    Y.host_room_id[0] = '\0';
    Y.host_address[0] = '\0';
    memset(Y.host_members, 0, sizeof Y.host_members);
    if (Y.state == YUZU_HOSTING) Y.state = YUZU_IDLE;
    pthread_mutex_unlock(&Y.mu);
    LOG("[host] stopped\n");
}

uint16_t yuzu_host_port(void) {
    pthread_mutex_lock(&Y.mu);
    uint16_t p = Y.host_running ? Y.host_port : 0;
    pthread_mutex_unlock(&Y.mu);
    return p;
}

void yuzu_host_info(char *room_id, size_t id_cap, char *address, size_t addr_cap) {
    pthread_mutex_lock(&Y.mu);
    if (room_id) { strncpy(room_id, Y.host_room_id, id_cap - 1); room_id[id_cap - 1] = '\0'; }
    if (address) { strncpy(address, Y.host_address, addr_cap - 1); address[addr_cap - 1] = '\0'; }
    pthread_mutex_unlock(&Y.mu);
}

// ---- host ENet server: accept members, answer the join handshake (stage B) ----
// The member-table helpers below must be called with Y.mu held.
static int host_member_count_locked(void) {
    int n = 0;
    for (int i = 0; i < HOST_MAX_MEMBERS; i++) if (Y.host_members[i].used) n++;
    return n;
}
static HostMember *host_find_peer_locked(ENetPeer *peer) {
    for (int i = 0; i < HOST_MAX_MEMBERS; i++)
        if (Y.host_members[i].used && Y.host_members[i].peer == peer) return &Y.host_members[i];
    return NULL;
}
static HostMember *host_find_nick_locked(const char *nick) {
    for (int i = 0; i < HOST_MAX_MEMBERS; i++)
        if (Y.host_members[i].used && !strncmp(Y.host_members[i].nickname, nick, sizeof Y.host_members[i].nickname))
            return &Y.host_members[i];
    return NULL;
}
static HostMember *host_find_ip_locked(const uint8_t ip[4]) {
    for (int i = 0; i < HOST_MAX_MEMBERS; i++)
        if (Y.host_members[i].used && !memcmp(Y.host_members[i].fake_ip, ip, 4)) return &Y.host_members[i];
    return NULL;
}
// Host itself sits at 192.168.0.1; allocated member IPs start at 192.168.1.1 (eden style).
static void host_alloc_ip_locked(uint8_t out[4]) {
    for (int i = 1; i < 255; i++)
        for (int j = 1; j < 255; j++) {
            uint8_t ip[4] = {192, 168, (uint8_t)i, (uint8_t)j};
            if (!host_find_ip_locked(ip)) { memcpy(out, ip, 4); return; }
        }
    out[0] = 192; out[1] = 168; out[2] = 0; out[3] = 0;
}

static void host_send(ENetPeer *peer, const YPacket *p) {
    if (!peer || !Y.host_server) return;
    ENetPacket *ep = enet_packet_create(yp_data(p), yp_size(p), ENET_PACKET_FLAG_RELIABLE);
    if (ep) enet_peer_send(peer, 0, ep);
}
static void host_flush(void) { if (Y.host_server) enet_host_flush(Y.host_server); }

// Relay a raw Proxy/Ldn packet to the other members, mirroring eden HandleProxyPacket/HandleLdnPacket routing:
// broadcast goes to everyone except the sender; unicast goes to the member owning remote fake IP. Hands the
// ENetPacket off to a peer when forwarded (caller must NOT destroy it); returns false when no target exists.
static bool host_forward(ENetPeer *sender, const uint8_t rip[4], bool broadcast, ENetPacket *ep) {
    if (!Y.host_server) { enet_packet_destroy(ep); return false; }
    bool handed = false;
    pthread_mutex_lock(&Y.mu);
    if (broadcast) {
        for (int i = 0; i < HOST_MAX_MEMBERS; i++) {
            HostMember *m = &Y.host_members[i];
            if (m->used && m->peer != sender) { enet_peer_send(m->peer, 0, ep); handed = true; }
        }
    } else {
        HostMember *m = host_find_ip_locked(rip);
        if (m) { enet_peer_send(m->peer, 0, ep); handed = true; }
    }
    pthread_mutex_unlock(&Y.mu);
    enet_host_flush(Y.host_server);
    if (!handed) enet_packet_destroy(ep);
    return handed;
}

static void send_reject(ENetPeer *peer, uint8_t type) {
    YPacket p; yp_init(&p); yp_w8(&p, type);
    host_send(peer, &p); host_flush(); yp_free(&p);
}

// Broadcast IdRoomInformation to every connected peer. The host itself is listed first at 192.168.0.1 so a
// joining client sees the room owner alongside its own row.
static void broadcast_room_information(void) {
    if (!Y.host_server) return;
    YPacket p; yp_init(&p);
    yp_w8(&p, IdRoomInformation);
    yp_str(&p, Y.host_name);
    yp_str(&p, Y.host_description);
    pthread_mutex_lock(&Y.mu);
    yp_w32(&p, Y.host_max_players);
    yp_w16(&p, Y.host_port);
    yp_str(&p, MHGU_GAME_NAME);
    yp_str(&p, Y.nick);
    // count = host self + connected members
    int n = 1 + host_member_count_locked();
    yp_w32(&p, (uint32_t)n);
    // host self row
    uint8_t host_ip[4] = {192, 168, 0, 1};
    yp_str(&p, Y.nick);
    yp_ip4(&p, host_ip);
    yp_str(&p, MHGU_GAME_NAME);
    yp_w64(&p, MHGU_TITLE_ID);
    yp_str(&p, MHGU_GAME_VERSION);
    yp_str(&p, ""); yp_str(&p, ""); yp_str(&p, "");
    for (int i = 0; i < HOST_MAX_MEMBERS; i++) {
        HostMember *m = &Y.host_members[i];
        if (!m->used) continue;
        yp_str(&p, m->nickname);
        yp_ip4(&p, m->fake_ip);
        yp_str(&p, m->game_name);
        yp_w64(&p, m->game_id);
        yp_str(&p, m->game_version);
        yp_str(&p, m->username);
        yp_str(&p, m->display_name);
        yp_str(&p, m->avatar_url);
    }
    pthread_mutex_unlock(&Y.mu);
    ENetPacket *ep = enet_packet_create(yp_data(&p), yp_size(&p), ENET_PACKET_FLAG_RELIABLE);
    if (ep) enet_host_broadcast(Y.host_server, 0, ep);
    enet_host_flush(Y.host_server);
    yp_free(&p);
}

// Mirror eden Room::HandleJoinRequest: full -> RoomIsFull; password -> WrongPassword; nickname invalid or
// taken -> NameCollision; preferred IP taken -> IpCollision; version -> VersionMismatch; otherwise assign a
// fake IP, add the member, broadcast RoomInformation, answer JoinSuccess.
static void handle_join_request(ENetPeer *peer, const uint8_t *data, uint32_t len) {
    YPacket p; yp_init(&p); yp_bytes(&p, data, len);
    char nick[33] = {0}, pass[65] = {0}, token[128] = {0};
    uint8_t pref[4] = {0xFF, 0xFF, 0xFF, 0xFF};
    uint32_t version = 0;
    yp_rstr(&p, nick, sizeof nick);
    yp_rbytes(&p, pref, 4);
    version = yp_r32(&p);
    yp_rstr(&p, pass, sizeof pass);
    yp_rstr(&p, token, sizeof token);
    bool parse_ok = yp_ok(&p);

    enum { DEC_NONE, DEC_FULL, DEC_PASS, DEC_NICK, DEC_IP, DEC_VERSION, DEC_OK } dec = DEC_NONE;
    uint8_t fake[4] = {0};
    HostMember *slot = NULL;

    pthread_mutex_lock(&Y.mu);
    if (!parse_ok) dec = DEC_PASS;
    else if (host_member_count_locked() >= (int)Y.host_max_players) dec = DEC_FULL;
    else if (strcmp(pass, Y.host_password) != 0) dec = DEC_PASS;
    else if (!nick_valid(nick) || host_find_nick_locked(nick)) dec = DEC_NICK;
    else {
        bool pref_set = memcmp(pref, "\xff\xff\xff\xff", 4) != 0;
        if (pref_set && host_find_ip_locked(pref)) dec = DEC_IP;
        else if (version != 1) dec = DEC_VERSION;
        else {
            if (pref_set) memcpy(fake, pref, 4); else host_alloc_ip_locked(fake);
            for (int i = 0; i < HOST_MAX_MEMBERS; i++)
                if (!Y.host_members[i].used) { slot = &Y.host_members[i]; break; }
            if (!slot) dec = DEC_FULL;
            else {
                memset(slot, 0, sizeof *slot);
                slot->peer = peer;
                memcpy(slot->fake_ip, fake, 4);
                strncpy(slot->nickname, nick, sizeof slot->nickname - 1);
                strncpy(slot->game_name, MHGU_GAME_NAME, sizeof slot->game_name - 1);
                slot->game_id = MHGU_TITLE_ID;
                strncpy(slot->game_version, MHGU_GAME_VERSION, sizeof slot->game_version - 1);
                slot->used = true;
                dec = DEC_OK;
            }
        }
    }
    pthread_mutex_unlock(&Y.mu);

    switch (dec) {
    case DEC_FULL: send_reject(peer, IdRoomIsFull); break;
    case DEC_PASS: send_reject(peer, IdWrongPassword); break;
    case DEC_NICK: send_reject(peer, IdNameCollision); break;
    case DEC_IP: send_reject(peer, IdIpCollision); break;
    case DEC_VERSION: {
        YPacket v; yp_init(&v); yp_w8(&v, IdVersionMismatch); yp_w32(&v, 1);
        host_send(peer, &v); host_flush(); yp_free(&v);
        break;
    }
    case DEC_OK: {
        broadcast_room_information();
        YPacket js; yp_init(&js); yp_w8(&js, IdJoinSuccess); yp_ip4(&js, fake);
        host_send(peer, &js); host_flush(); yp_free(&js);
        char ip[16]; snprintf(ip, sizeof ip, "%d.%d.%d.%d", fake[0], fake[1], fake[2], fake[3]);
        LOG("[host] member joined nick=%.32s ip=%s members=%d\n", nick, ip, host_member_count_locked() + 1);
        break;
    }
    default: break;
    }
    yp_free(&p);
}

// IdSetGameInfo: record the member's game name / id / version for RoomInformation rows.
static void handle_set_game_info(ENetPeer *peer, const uint8_t *data, uint32_t len) {
    YPacket p; yp_init(&p); yp_bytes(&p, data, len);
    char gname[64] = {0}, gver[32] = {0};
    uint64_t gid = 0;
    yp_rstr(&p, gname, sizeof gname);
    gid = yp_r64(&p);
    yp_rstr(&p, gver, sizeof gver);
    bool ok = yp_ok(&p);
    yp_free(&p);
    if (!ok) return;
    pthread_mutex_lock(&Y.mu);
    HostMember *m = host_find_peer_locked(peer);
    if (m) {
        strncpy(m->game_name, gname, sizeof m->game_name - 1);
        m->game_id = gid;
        strncpy(m->game_version, gver, sizeof m->game_version - 1);
    }
    pthread_mutex_unlock(&Y.mu);
}

static void *host_server_thread(void *arg) {
    (void)arg;
    ENetEvent ev;
    while (Y.host_server_running) {
        int net = enet_host_service(Y.host_server, &ev, SERVICE_TIMEOUT_MS);
        if (net <= 0) continue;
        switch (ev.type) {
        case ENET_EVENT_TYPE_CONNECT: {
            char ip[40] = {0};
            if (ev.peer) enet_address_get_host_ip(&ev.peer->address, ip, sizeof ip);
            LOG("[host] peer connected %s\n", ip);
            break;
        }
        case ENET_EVENT_TYPE_RECEIVE: {
            if (ev.packet->dataLength == 0) { enet_packet_destroy(ev.packet); break; }
            uint8_t type = ev.packet->data[0];
            const uint8_t *rest = ev.packet->data + 1;
            uint32_t rlen = (uint32_t)ev.packet->dataLength - 1;
            switch (type) {
            case IdJoinRequest: handle_join_request(ev.peer, rest, rlen); break;
            case IdSetGameInfo: handle_set_game_info(ev.peer, rest, rlen); break;
            case IdProxyPacket: {
                // Stage C: deliver to our own native stack first (so the local AP game sees the member's game
                // traffic), then relay member-to-member (raw packet, same as eden).
                static int hp_rx = 0;
                if (++hp_rx <= 8 || hp_rx % 40 == 0)
                    LOG("[host] recv ProxyPacket #%u (%u bytes)\n", hp_rx, rlen);
                proxy_parse_deliver(rest, rlen, "host-proxy");
                YPacket q; yp_init(&q); yp_bytes(&q, rest, rlen);
                yp_skip(&q, 1);                       // local family
                uint8_t lip[4]; yp_rbytes(&q, lip, 4);
                yp_skip(&q, 2);                       // local port
                yp_skip(&q, 1);                       // remote family
                uint8_t rip[4]; yp_rbytes(&q, rip, 4);
                yp_skip(&q, 2);                       // remote port
                yp_skip(&q, 1);                       // protocol
                uint8_t bcast = yp_r8(&q);
                bool ok = yp_ok(&q);
                yp_free(&q);
                if (ok) host_forward(ev.peer, rip, bcast != 0, ev.packet);
                else enet_packet_destroy(ev.packet);
                ev.packet = NULL;
                break;
            }
            case IdLdnPacket: {
                // Stage C: feed the local native LDN stack (Connect registers the member node, Disconnect drops
                // it, SyncNetwork/ScanResp refresh), then relay the control frame to the other members.
                static int hl_rx = 0;
                if (++hl_rx <= 8)
                    LOG("[host] recv LdnPacket #%u (%u bytes)\n", hl_rx, rlen);
                handle_ldn(rest, rlen);
                YPacket q; yp_init(&q); yp_bytes(&q, rest, rlen);
                yp_skip(&q, 1);                       // ldn type
                uint8_t lip[4]; yp_rbytes(&q, lip, 4);
                uint8_t rip[4]; yp_rbytes(&q, rip, 4);
                uint8_t bcast = yp_r8(&q);
                bool ok = yp_ok(&q);
                yp_free(&q);
                if (ok) host_forward(ev.peer, rip, bcast != 0, ev.packet);
                else enet_packet_destroy(ev.packet);
                ev.packet = NULL;
                break;
            }
            default: break;
            }
            if (ev.packet) enet_packet_destroy(ev.packet);
            break;
        }
        case ENET_EVENT_TYPE_DISCONNECT: {
            bool was_member = false;
            pthread_mutex_lock(&Y.mu);
            HostMember *m = host_find_peer_locked(ev.peer);
            if (m) { m->used = false; was_member = true; }
            pthread_mutex_unlock(&Y.mu);
            if (was_member) {
                LOG("[host] member disconnected, remaining=%d\n", host_member_count_locked());
                broadcast_room_information();
            }
            if (ev.peer) enet_peer_disconnect(ev.peer, 0);
            break;
        }
        default: break;
        }
    }
    return NULL;
}

// ---- background ENet handshake probe ----
// Opens a throwaway ENet host per room, sends only the ENet connect handshake and waits for the CONNECT
// ACK; it never sends a join request / game info, so it does not occupy a room slot or leave a ghost session.
// The host is destroyed right after. RTT >= PING_MAX_MS is treated as unreachable and skipped (not persisted).
#define PING_TIMEOUT_MS 1500
#define PING_MAX_MS 300
static long probe_one_enet(const char *host, uint16_t port) {
    if (!host || !host[0]) return -2;
    ENetHost *h = enet_host_create(NULL, 1, NUM_CHANNELS, 0, 0);
    if (!h) { LOG("[probe] enet host create fail %s:%u\n", host, port ? port : 24872); return -2; }
    ENetAddress addr;
    if (enet_address_set_host(&addr, host) != 0) {
        LOG("[probe] resolve fail %s:%u\n", host, port ? port : 24872);
        enet_host_destroy(h); return -2;
    }
    addr.port = port ? port : 24872;
    ENetPeer *peer = enet_host_connect(h, &addr, NUM_CHANNELS, 0);
    if (!peer) {
        LOG("[probe] enet connect fail %s:%u\n", host, port ? port : 24872);
        enet_host_destroy(h); return -2;
    }
    uint64_t t0 = SDL_GetTicksNS();
    ENetEvent ev;
    long ms = -2;
    int rc = enet_host_service(h, &ev, PING_TIMEOUT_MS);
    if (rc > 0 && ev.type == ENET_EVENT_TYPE_CONNECT) {
        uint64_t t1 = SDL_GetTicksNS();
        ms = (long)((t1 - t0) / 1000000);
        if (ms < 0) ms = 0;
        if (ms >= PING_MAX_MS) {
            LOG("[probe] slow %s:%u %ld ms (>= %d, skip)\n", host, port ? port : 24872, ms, PING_MAX_MS);
            ms = -2;
        } else {
            LOG("[probe] ok %s:%u %ld ms\n", host, port ? port : 24872, ms);
        }
    } else {
        LOG("[probe] unreachable %s:%u rc=%d\n", host, port ? port : 24872, rc);
    }
    enet_peer_disconnect(peer, 0);
    enet_host_destroy(h);
    return ms;
}

static pthread_mutex_t probe_mu = PTHREAD_MUTEX_INITIALIZER;
static bool probe_running = false; static int probe_done = 0, probe_total = 0;

static void *probe_thread(void *arg) {
    (void)arg;
    pthread_mutex_lock(&Y.mu);
    int n = Y.lobby_n; if (n > YUZU_LOBBY_MAX) n = YUZU_LOBBY_MAX;
    YuzuLobbyEntry snap[YUZU_LOBBY_MAX];
    for (int i = 0; i < n; i++) snap[i] = Y.lobby[i];
    pthread_mutex_unlock(&Y.mu);
    // Probe order: CN(1) -> LATAM(2) -> other overseas(3) -> unknown(0), original order within each band.
    int order[YUZU_LOBBY_MAX], m = 0;
    for (int band = 1; band <= 3; band++)
        for (int i = 0; i < n; i++) if (snap[i].region == band) order[m++] = i;
    for (int i = 0; i < n; i++) if (snap[i].region == 0) order[m++] = i;
    pthread_mutex_lock(&probe_mu); probe_running = true; probe_done = 0; probe_total = n; pthread_mutex_unlock(&probe_mu);
    for (int k = 0; k < m; k++) {
        int i = order[k];
        long ms = probe_one_enet(snap[i].address, snap[i].port);
        pthread_mutex_lock(&Y.mu);
        if (i < Y.lobby_n) Y.lobby[i].ping_ms = (int)ms;
        pthread_mutex_unlock(&Y.mu);
        pthread_mutex_lock(&probe_mu); probe_done = k + 1; pthread_mutex_unlock(&probe_mu);
    }
    pthread_mutex_lock(&Y.mu); ping_save(); pthread_mutex_unlock(&Y.mu);  // persist saved latency for next open
    pthread_mutex_lock(&probe_mu); probe_running = false; pthread_mutex_unlock(&probe_mu);
    return NULL;
}

void yuzu_probe_all(void) {
    yuzu_init();
    pthread_mutex_lock(&probe_mu);
    bool busy = probe_running;
    pthread_mutex_unlock(&probe_mu);
    if (busy) return;  // a probe round is already running
    pthread_mutex_lock(&Y.mu);
    for (int i = 0; i < Y.lobby_n; i++) Y.lobby[i].ping_ms = -1;
    pthread_mutex_unlock(&Y.mu);
    pthread_t t;
    if (pthread_create(&t, NULL, probe_thread, NULL) == 0) pthread_detach(t);
}

bool yuzu_probe_state(bool *running, int *done, int *total) {
    pthread_mutex_lock(&probe_mu);
    if (running) *running = probe_running;
    if (done) *done = probe_done;
    if (total) *total = probe_total;
    pthread_mutex_unlock(&probe_mu);
    return true;
}
