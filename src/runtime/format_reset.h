// Factory reset from the settings menu ("Format"): restore every setting to its default, clear the shader /
// program / pipeline caches and the debug working files, while keeping the game's resource files (exefs/romfs,
// mods, cheats) and the save data.
//
// The caches cannot be wiped safely inside this run: the renderer writes them back on exit (atexit pipeline
// save, programs.bin). So the menu only drops a pending mark; the actual deletion runs very early in the next
// process, before the config is loaded and the renderer starts (main.c -> format_reset_on_boot).
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

// Mark the next start-up to wipe settings, caches and debug state. Call after the in-menu confirmation.
void format_reset_request(void);

// Consume the pending mark at start-up (before config load / renderer): delete the covered files and caches,
// keep saves and resources. A no-op when no mark was written.
void format_reset_on_boot(void);

#ifdef __cplusplus
}
#endif
