// Local play (the Switch's local wireless, nn::ldn) over IP: one player's game hosts a hub, the others join it by
// address. ldn.c is nn::ldn plus the link between the games (TCP: each client keeps one connection to the host,
// which relays); vsock.c is nn::socket on a virtual network: the sockets the game opens for its own traffic exist
// only here, their packets travel inside the link. On the native LAN/hub backend addresses follow the Switch
// local-wireless style (169.254.x.n, host n = 1); on the yuzu/eden ENet backend they keep the room's fake
// 192.168.x.y end to end (route A), so the game sees the network it expects.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// A packet of the virtual network (fields in host byte order, as sent inside the link after the frame header).
enum { VPROTO_UDP = 0, VPROTO_TCP = 1 };
enum { VTCP_DATA = 0, VTCP_SYN, VTCP_SYNACK, VTCP_FIN, VTCP_RST };
typedef struct {
    uint32_t src_ip, dst_ip;
    uint16_t src_port, dst_port;
    uint8_t proto, kind;  // VPROTO_*; for TCP VTCP_*
    uint16_t pad;
} VPacket;

// MHGU_LOG_NET=2: every nn::ldn / nn::socket call (the first 40 of each, then every 1000th), with r0-r2.
#define NTRACE()                                                                                                   \
    do {                                                                                                           \
        const char *nt_ = ENV("MHGU_LOG_NET");                                                                     \
        static int ntn_;                                                                                           \
        if (nt_ && atoi(nt_) >= 2 && (ntn_++ < 40 || ntn_ % 1000 == 0))                                            \
            LOG("[net] %s #%d (%x, %x, %x)\n", __func__, ntn_, ARG(0), ARG(1), ARG(2));                            \
    } while (0)

// ldn.c
int network_backend(void);
bool ldn_offline(void);
bool recomp_multiplayer_active(void);
bool ldn_crossplay(void);
#define HITSYNC_UDP_PORT 47318
void hitsync_udp_received(uint32_t,const void*,uint32_t);
void hitsync_tick(void);
void hitsync_aux_received(const void*,uint32_t);
void partsync_init(void);
void partsync_aux_received(const void *data, uint32_t len);
bool ldn_net_up(void);           // a network exists (hosting with it created, or joined)
bool ldn_hosting(void);          // we host it
// The hub's players and their maximum, and an id for it (a hash of its session id: the same in every player's
// game); false: no hub.
bool ldn_party(int *n, int *max, char *id, size_t size);
uint32_t ldn_trial_peer(void); // sole connected peer, or zero if ambiguous
uint32_t ldn_own_ip(void);        // 0 without a network
uint32_t ldn_broadcast_ip(void);
bool a_ldn_has_peer(uint32_t ip);
bool ldn_join_has_peer(uint32_t ip);
void ldn_send(const VPacket *p, const void *data, uint32_t len);  // from a local socket: into the network
void ldn_send_aux(const void *data, uint32_t len);  // the port's own message to every other game (reliable)
// The hub server (internet hubs) for the settings menu: its last known state for these settings (ini Server, Key),
// from a search, a hosted hub or a check; ms: the answer's round trip, hubs: listed for the key (-1: not known).
enum { HUB_UNKNOWN, HUB_CHECKING, HUB_OFF, HUB_ONLINE, HUB_NOT_FOUND, HUB_UNREACHABLE, HUB_LOST, HUB_NO_ANSWER,
       HUB_BUSY, HUB_VERSION, HUB_REFUSED };
int ldn_hub_status(const char *server, const char *key, int *ms, int *hubs);  // HUB_*
void ldn_hub_check(const char *server, const char *key);  // asks the server for its hubs, in a thread

// Public-room browser (settings menu): a cached copy of the last hub-server LIST, read by the browse page.
typedef struct {
    char ssid[33];
    int count, max;
    uint64_t hub;
    uint8_t bssid[6], session[16];
} LdnBrowseEntry;
void ldn_browse_refresh(const char *server, const char *key);  // re-ask the server in a thread
int ldn_browse_state(void);          // HUB_*
int ldn_browse_count(void);
bool ldn_browse_entry(int i, LdnBrowseEntry *out);
bool ldn_code_normalize(const char *typed, char *out);
bool ldn_session_code(char *out, size_t size);
bool ldn_join_code(const char *code, const char *server);
enum { LDN_INVITE_NONE, LDN_INVITE_SEARCHING, LDN_INVITE_READY, LDN_INVITE_NOT_FOUND, LDN_INVITE_FAILED, LDN_INVITE_OLD_SERVER };
int ldn_invite_state(char *code, size_t size);

// Friends (link version 4): this install's friend code and the list, in the save folder (friends-id.bin,
// friends.txt); the hub server tells each player which of the friends it lists are online and list it back.
#define LDN_FRIENDS_MAX 64
enum { LDN_FRIEND_UNKNOWN, LDN_FRIEND_OFFLINE, LDN_FRIEND_ONLINE, LDN_FRIEND_HOSTING, LDN_FRIEND_IN_HUB, LDN_FRIEND_BUSY };
typedef struct {
    char code[24];  // "ABCD-EFGH-JKMN-PQRS"
    char name[33];
    char hub[9];    // their hub's session code ("": none known)
    int state;      // LDN_FRIEND_*
    bool mutual;    // they list you back (the hub server told so this session): a friend to the game itself too
    bool invited, invites_us;
} LdnFriend;
bool ldn_can_invite(void);
const char *ldn_friend_invite(const char *code);
void ldn_friends_start(void);                    // the thread that keeps the friends' states (at start)
void ldn_my_friend_code(char *out, size_t size);  // "ABCD-EFGH-JKMN-PQRS"
int ldn_friends(LdnFriend *out, int max, int *server_state);  // a copy of the list; server_state: HUB_* of the last ask
const char *ldn_friend_add(const char *code_and_name);  // NULL: added; else why not (a text to translate)
void ldn_friend_remove(const char *code);
// Friend requests: players who added you while you haven't added them (ini FriendRequests: Off, none). Accepting adds
// them; a rejected one stays out until the game restarts, unless you add that player yourself.
typedef struct { char code[24], name[33]; } LdnRequest;
int ldn_friend_requests(LdnRequest *out, int max);
void ldn_friend_request_answer(const char *code, bool accept);
// The other hunters in your hub whose game (link version 4, FriendRequests On) shared its friend code.
enum { LDN_HUNTER_ADD, LDN_HUNTER_ADDED, LDN_HUNTER_FRIEND };  // not in your list, in it (a request), a friend
typedef struct { char code[24], name[33]; int state; } LdnHunter;
int ldn_hub_hunters(LdnHunter *out, int max);


// Recomp 0.23.5 friend identity, game friendship and Discord invitations.
uint64_t ldn_account_id(void);
int ldn_friend_account_ids(uint64_t *out, int max);
int ldn_game_friends(uint64_t *ids, char (*names)[33], int max);
bool ldn_join_secret(char *out, size_t size);
void ldn_join_from_secret(const char *secret);
void friends_aux_received(const void *data, uint32_t len);
// vsock.c
void vsock_deliver(const VPacket *p, const void *data, uint32_t len);  // from the network to the local sockets
void vsock_dump_sockets(const char *tag);  // A024 diagnostic: dump the virtual socket table
void vsock_peer_gone(uint32_t ip);  // a node left: its TCP connections end
void vsock_network_down(void);      // the network is gone: every connection ends, queues empty

// yuzu room backend hooks: yuzu_room.c feeds the adapted packets/info into the native ldn state (ldn.c).
void ldn_yuzu_deliver(const VPacket *p, const void *data, uint32_t len);
void ldn_yuzu_info(const uint8_t *info, uint32_t size);
void ldn_yuzu_log_netinfo(const uint8_t *info, uint32_t size, const char *tag);  // diagnostic dump only
void ldn_yuzu_add_node(const uint8_t *node, uint32_t size);  // LdnConnect: register a remote NodeInfo(0x40)
void ldn_yuzu_remove_node(const uint8_t *node, uint32_t size);  // LdnDisconnect: drop that remote node
bool ldn_yuzu_local_ap(uint8_t *info, uint32_t size);  // AP: copy local NetworkInfo (native->eden IPs) out
void ldn_yuzu_down(void);

// emsync.c: small monsters synced between the players in a zone
void emsync_tick(void);             // each frame, from the game's input polling
void emsync_aux_received(const void *data, uint32_t len);  // an F_AUX message from another game

// hle/hpscale.c: large monster HP by the number of hunters; the host's settings go to the others
void hpscale_tick(void);            // each frame, from the game's input polling
void hpscale_aux_received(const void *data, uint32_t len);

#ifdef __cplusplus
}
#endif

// Experimental sidecar negotiation; no guest state modification.
#ifdef __cplusplus
extern "C" {
#endif
bool quest_join_trial_enabled(void);
// Game-thread, read-only two-peer native slot consistency check.
bool quest_join_native_pair(uint32_t *local_slot,uint32_t *peer_slot);
// A staged remote actor is not yet a participant in auxiliary monster sync.
bool quest_join_actor_pending(unsigned slot);
void quest_join_trial_toggle(void);
void quest_join_trial_request(void);
void quest_join_trial_cancel(void);
void quest_join_trial_tick(void);
void quest_join_trial_manager_boundary(void);
void quest_join_local_observe(void);
void quest_work_observer_request(void);
void quest_B_entry_request(void);
bool quest_B_entry_blocks_native(void);
void quest_restore_motion_probe_request(void);
void quest_area_diagnostic_request(void);
void quest_creation_diagnostic_request(void);
void quest_partial_restore_request(void);
void quest_portable_capture_request(void);
void quest_portable_apply_request(void);
void quest_portable_seed_request(void);
void quest_portable_poll(void);
void quest_retirement_request(void);
void quest_retirement_poll(void);
void quest_resource_trial_request(void);
void quest_resource_binding_request(void);
void quest_resource_compare_cancel(void);
void quest_resource_compare_delay(unsigned seconds);
unsigned quest_resource_compare_window_status(void);
void quest_join_trial_cancelwindow_request(void);
void quest_resource_compare_request(uint32_t request,uint32_t checksum,uint32_t signature,uint32_t minutes,uint32_t rate_bits);
void quest_progress_binding_request(void);
void quest_absent_target_request(void);
void quest_clock_capture_request(void);
void quest_clock_apply_request(void);
uint64_t hpscale_checkpoint_signature(void);
bool quest_join_trial_receive(const VPacket*,const void*,uint32_t);
void quest_live_join_request(void);
const char* quest_live_join_status(void);
bool quest_live_join_block_monster_action(uint32_t enemy);
int quest_live_join_world_role(void);
bool quest_live_join_receive(const VPacket*,const void*,uint32_t);

#ifdef __cplusplus
}
#endif

uint32_t ldn_invite_take(void);
bool ldn_invite_current(uint32_t gen);
void ldn_scan_invite_only(bool on);
int ldn_scan_rows(void);
enum { LDN_KICK_CLASS=1, LDN_KICK_STYLE, LDN_KICK_MOVES };
bool ldn_autokick(int slot,int why,const char *name);
void ldn_autokick_tick(int my_slot);
