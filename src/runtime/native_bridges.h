#pragma once
#include <stdbool.h>
#include "cpu.h"

#define NATIVE_BRIDGE_ABI 0x0001001bu
#define NATIVE_BRIDGE_COUNT 27
#define CPU_HOOK_BYPASS 48

#ifdef __cplusplus
extern "C" {
#endif
extern uint8_t g_native_bridge_active[NATIVE_BRIDGE_COUNT];
void mhgu_native_entry(Cpu *c, unsigned slot, GuestFn original);
bool native_bridge_bind(uint32_t addr, const char *name, GuestFn handler, bool outer);
bool native_bridge_original(Cpu *c, uint32_t addr);
bool fnhook_builtin_shadowed(uint32_t addr, bool outer);
#ifdef __cplusplus
}
#endif
