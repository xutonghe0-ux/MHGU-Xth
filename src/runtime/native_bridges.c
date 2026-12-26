// Built-in adapters enter their native game bodies without a detour dispatch,
// address-table lookup or recursive FN_ENTER. Foreign hooks keep their priority.
#include "native_bridges.h"
#include "gamelib.h"
#include "rt.h"
#include <pthread.h>

uint8_t g_native_bridge_active[NATIVE_BRIDGE_COUNT];
static const uint32_t entries[NATIVE_BRIDGE_COUNT] = {
#define NATIVE_BRIDGE(slot, addr) [slot] = addr,
#include "native_bridge_entries.inc"
#undef NATIVE_BRIDGE
};
static struct { GuestFn handler; uint32_t detour; bool outer; } bindings[NATIVE_BRIDGE_COUNT];
static pthread_mutex_t bind_lock = PTHREAD_MUTEX_INITIALIZER;

// These are static code and CPU pointers, never a pointer into a host stack.
// Copies of Cpu may inherit the bytes but cannot borrow another Cpu's binding.
typedef struct { GuestFn original; Cpu *owner; uint32_t addr; } Continuation;
#define CPU_NATIVE_CONT 64
_Static_assert(CPU_NATIVE_CONT >= 56 + sizeof(void *), "separate from dispatch cache");
_Static_assert(CPU_NATIVE_CONT + sizeof(Continuation) <= sizeof(((Cpu *)0)->_pad), "continuation fits Cpu padding");

bool native_bridge_bind(uint32_t addr, const char *name, GuestFn handler, bool outer) {
    uint32_t detour = hle_register(name, handler);
    if (gamelib_has_native_bridges()) {
        for (unsigned i = 0; i < NATIVE_BRIDGE_COUNT; i++) {
            if (entries[i] != addr) continue;
            // Settings apply may run on another thread. Records are immutable
            // after publication; a duplicate apply never writes a live record.
            pthread_mutex_lock(&bind_lock);
            if (__atomic_load_n(&g_native_bridge_active[i], __ATOMIC_ACQUIRE)) {
                bool same = bindings[i].handler == handler && bindings[i].detour == detour && bindings[i].outer == outer;
                pthread_mutex_unlock(&bind_lock);
                return same;
            }
            bindings[i].handler = handler;
            bindings[i].detour = detour;
            bindings[i].outer = outer;
            __atomic_store_n(&g_native_bridge_active[i], 1, __ATOMIC_RELEASE);
            pthread_mutex_unlock(&bind_lock);
            return true;
        }
    }
    return outer ? fnhook_set_outer(addr, detour) : fnhook_set(addr, detour);
}

bool native_bridge_original(Cpu *c, uint32_t addr) {
    Continuation continuation;
    memcpy(&continuation, c->_pad + CPU_NATIVE_CONT, sizeof continuation);
    if (continuation.owner != c || continuation.addr != addr || !continuation.original) return false;
    if (__builtin_expect(g_fnprof, 0)) fnprof_hit(addr, c->r[14], c->r[0], c->r[1], c->r[2]);
    continuation.original(c);
    return true;
}

void mhgu_native_entry(Cpu *c, unsigned slot, GuestFn original) {
    uint32_t addr = entries[slot];  // slot is a generated constant validated by gen.py
    if (__builtin_expect(g_fnprof, 0)) fnprof_hit(addr, c->r[14], c->r[0], c->r[1], c->r[2]);
    uint32_t bypass;
    memcpy(&bypass, c->_pad + CPU_HOOK_BYPASS, sizeof bypass);
    if (bypass == addr) {
        bypass = 0;
        memcpy(c->_pad + CPU_HOOK_BYPASS, &bypass, sizeof bypass);
        original(c);
        return;
    }
    bool outer = bindings[slot].outer;
    if (fnhook_builtin_shadowed(addr, outer)) {
        if (!fnhook_enter(c, addr)) original(c);
        return;
    }
    Continuation previous;
    memcpy(&previous, c->_pad + CPU_NATIVE_CONT, sizeof previous);
    Continuation current = {.original=original, .owner=c, .addr=addr};
    memcpy(c->_pad + CPU_NATIVE_CONT, &current, sizeof current);
    c->pc = bindings[slot].detour;
    bindings[slot].handler(c);
    memcpy(c->_pad + CPU_NATIVE_CONT, &previous, sizeof previous);
}
