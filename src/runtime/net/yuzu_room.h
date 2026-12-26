// yuzu/eden room backend for MHGU (station only: we join someone else's room over ENet).
// Mirrors eden src/network/room_member.{h,cpp}; data packets are adapted to the native VPacket/vsock layer.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "net.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { YUZU_IDLE, YUZU_JOINING, YUZU_JOINED, YUZU_ERROR, YUZU_HOSTING };

enum { YERR_NONE, YERR_LOST, YERR_NAME_COLLISION, YERR_IP_COLLISION, YERR_WRONG_VERSION, YERR_WRONG_PASSWORD,
       YERR_ROOM_FULL, YERR_HOST_BANNED, YERR_KICKED, YERR_CANT_CONNECT, YERR_BAD_NICK, YERR_UNKNOWN };

typedef struct {
    char nickname[33];
    uint8_t fake_ip[4];
    char game_name[64];
    uint64_t game_id;
    char game_version[32];
    char username[33];
    char display_name[33];
    char avatar_url[128];
} YuzuMember;

typedef struct {
    char name[64];
    char description[128];
    uint32_t member_slots;
    uint16_t port;
    char preferred_game[64];
    char host_username[33];
    int n_members;
    YuzuMember members[254];
} YuzuRoomInfo;

// One row of the HTTP lobby list (/lobby), cached for the settings panel.
typedef struct {
    char address[64];
    uint16_t port;
    char name[64];
    char description[128];
    char owner[33];
    char game_name[64];
    uint64_t game_id;
    uint32_t max_players;
    uint32_t net_version;
    bool has_password;
    char external_guid[65];
    int count;
    int ping_ms;  // -1 not probed / probing, -2 unreachable or timed out, >=0 measured TCP connect ms
    int region;   // 1 CN, 2 LATAM, 3 other overseas, 0 unknown/default (room-name best-effort hint)
} YuzuLobbyEntry;

#define YUZU_LOBBY_MAX 256

// Best-effort region hint from the room name: 1 CN, 2 LATAM, 3 other overseas, 0 unknown.
int yuzu_region(const char *name);

void yuzu_init(void);

int yuzu_state(void);
int yuzu_error(void);
const YuzuRoomInfo *yuzu_room(void);
void yuzu_room_copy(YuzuRoomInfo *out);  // locked snapshot for panel readers
const char *yuzu_state_text(void);
uint32_t yuzu_rtt_ms(void);  // ENet RTT ms to the host; 0 when not joined
bool yuzu_nick_valid(const char *nick);  // server nickname rule: 4-20, letters/digits/space/./_/-

// ---- HTTP lobby (Java HttpURLConnection bridge; JSON parsed here) ----
// lobby_url comes from the panel draft (the native g_config is the startup snapshot and does not track unsaved edits).
void yuzu_lobby_refresh(const char *lobby_url);  // background thread
int yuzu_lobby_state(void);     // HUB_* from net.h
int yuzu_lobby_count(void);
bool yuzu_lobby_entry(int i, YuzuLobbyEntry *out);

// Background TCP-connect probe of every listed room; fills ping_ms. Serial, timed out per room.
void yuzu_probe_all(void);
bool yuzu_probe_state(bool *running, int *done, int *total);

// ---- room connection ----
// Join a room directly at host[:port] (port 0: default 24872). Starts the ENet thread.
// direct=true: manual IP entry (YuzuHost); inbound SyncNetwork/ScanResp snapshots are filtered by the
// joined room's session_id/bssid so a foreign/fake AP on the same relay cannot overwrite our station table.
// direct=false: picked from the HTTP lobby list; no attribution filtering (unchanged legacy behavior).
bool yuzu_join(const char *host, uint16_t port, const char *nick, const char *password, const char *token, bool direct);
// Called by the native LDN layer once a station connect adopts a snapshot: cache that room's session/bssid
// for attribution filtering. No-op for lobby joins (direct=false).
void yuzu_attr_note(const uint8_t session[16], const uint8_t bssid[6]);
void yuzu_leave(void);
void yuzu_on_resumed(void);  // F: rejoin the last room if it dropped while the app was backgrounded
bool yuzu_active(void);  // joined: game data packets go out through this backend
bool yuzu_my_ip(uint8_t out[4]);  // room-assigned fake IP (IdJoinSuccess); false when not joined

// ---- host side (we open our own room and announce it to the web hub) ----
// Stage A: control-plane registration/heartbeat/delete only; the ENet server (data plane) comes later.
// name/description/password: room meta; port 0: default room port; max_players: member slots;
// lobby_url: hub base URL (empty: built-in default).
void yuzu_host_start(const char *nick, const char *name, const char *description, const char *password,
                     uint16_t port, uint32_t max_players, const char *lobby_url);
void yuzu_host_stop(void);
bool yuzu_hosting(void);
uint16_t yuzu_host_port(void);  // announced ENet server port; 0 when not hosting
// Snapshot the announced host room's public id and hub-returned address (for the panel / diagnostics).
void yuzu_host_info(char *room_id, size_t id_cap, char *address, size_t addr_cap);

// Outbound adaptation: a local virtual-network packet -> eden ProxyPacket (ZSTD) over ENet.
void yuzu_send_packet(const VPacket *p, const void *data, uint32_t len);

// ---- cached remote LDN networks (ScanResp / SyncNetwork, 0x480 NetworkInfo) ----
// Populated by inbound LdnPacket; the native scan HLE injects these into the game's found list.
#define YUZU_NETINFO_SIZE 0x480
#define YUZU_NODEINFO_SIZE 0x40
int yuzu_net_count(void);
bool yuzu_net_info(int i, uint8_t out[YUZU_NETINFO_SIZE], uint8_t out_host_ip[4]);
void yuzu_nets_clear(void);  // empty cached remote AP snapshots on LDN leave; BSSID dedupe unchanged
void yuzu_probe_reset(void);  // re-arm probe quota on LDN leave while still joined to the ENet room

// Outbound LdnConnect / LdnDisconnect: our NodeInfo (0x40) to that network's host (eden-segment IP).
void yuzu_send_connect(const uint8_t host_ip[4], const uint8_t node[YUZU_NODEINFO_SIZE]);
void yuzu_send_disconnect(const uint8_t host_ip[4], const uint8_t node[YUZU_NODEINFO_SIZE]);

#ifdef __cplusplus
}
#endif
