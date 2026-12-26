#include "format_reset.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <SDL3/SDL.h>

// App home (Android: Android/data/<pkg>/files; standalone: MHGU_HOME). Saves live under MHGURecomp/save, the
// game resources under data/ (or the chosen MHGU_DATA_DIR) — neither is touched here.
static void home_dir(char *buf, size_t size) {
    const char *home = getenv("MHGU_HOME");
    if (home && *home)
        snprintf(buf, size, "%s", home);
    else
        snprintf(buf, size, ".");
}

// Recursively remove a directory tree (fs.c's rm_rf pattern): files unlinked, then the empty dirs rmdir'd.
static int rm_rf(const char *p, bool keep_root) {
    struct stat info;
    if (lstat(p, &info) != 0) return 0;
    if (!S_ISDIR(info.st_mode) || S_ISLNK(info.st_mode)) return remove(p);
    DIR *d = opendir(p);
    if (!d) return remove(p);  // not a directory: unlink the file (ENOENT is fine)
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char c[2048];
        snprintf(c, sizeof c, "%s/%s", p, e->d_name);
        rm_rf(c, false);
    }
    closedir(d);
    return keep_root ? 0 : rmdir(p);
}

// Settings/menu layout, shipped pipeline list, debug dumps and DEV command/environment/snapshot files.
// Deleted on the wiped start so the config is rebuilt from defaults. log.txt / log_prev.txt stay: the running
// process holds the log handle, and the next standalone start rotates them itself.
static const char *kFiles[] = {
    "gamepad_mappings.txt", "gamepad_mappings.txt.tmp", "yuzu_ping.ini",
    "touch_shortcut.txt", "touch_cat_shortcut.txt", "touch_wheel.txt",
    "touch_wheel_presets.txt", "touch_wheel_presets.txt.tmp",
    "menus_learned.txt", "chat_box.txt", "window.txt", "mods/load_order.txt",
    "mods/load_order.txt.tmp",
    "mhgurecomp.ini",   // host settings (rebuilt from defaults when missing)
    "forge_imgui.ini",  // menu window positions / layout
    "pipelines.list",   // shipped pipeline list
    "mgr_dump.bin",     // debug snapshot dump
    "control.txt",      // DEV: debug command file
    "env.txt",          // DEV: debug environment overrides
    "plsnap.bin",       // DEV: player snapshot
    "game_folder_bad.txt",  // stale "game files rejected" marker
    NULL
};

// Shader / SPIR-V / translated-program / Vulkan pipeline cache. Rebuilt on the next run (first hunts recompile).
static const char *kDirs[] = { "cache", "touch_layouts", "touch_icons", NULL };

void format_reset_request(void) {
    char root[1100], mark[1200];
    home_dir(root, sizeof root);
    snprintf(mark, sizeof mark, "%s/.format_pending", root);
    FILE *f = fopen(mark, "w");
    if (f) fclose(f);
    SDL_Log("[format] reset requested: settings, caches and debug state wiped on next start; saves and resources kept\n");
}

void format_reset_on_boot(void) {
    char root[1100], mark[1200];
    home_dir(root, sizeof root);
    snprintf(mark, sizeof mark, "%s/.format_pending", root);
    struct stat st;
    if (stat(mark, &st) != 0) return;  // no pending factory reset

    // Resolve the resource root before resetting configuration. Only the known
    // generated cache directory/list are removed; never walk exefs or romfs.
    const char *resource_root=getenv("MHGU_DATA_DIR");
    char fallback[1200];
    if(!resource_root||!*resource_root){snprintf(fallback,sizeof fallback,"%s/data",root);resource_root=fallback;}
    char game_main[1600];struct stat game_info;
    snprintf(game_main,sizeof game_main,"%s/exefs/main",resource_root);
    if(!stat(game_main,&game_info)&&S_ISREG(game_info.st_mode)){
        char cache[1600],list[1600];
        snprintf(cache,sizeof cache,"%s/cache",resource_root);
        snprintf(list,sizeof list,"%s/pipelines.list",resource_root);
        rm_rf(cache,false);remove(list);
        SDL_Log("[format] resource-folder shader cache cleared: %s\n",resource_root);
    }
    for (int i = 0; kFiles[i]; ++i) {
        char p[1200];
        snprintf(p, sizeof p, "%s/%s", root, kFiles[i]);
        remove(p);
    }
    // Legacy layouts/templates can otherwise repopulate freshly cleared weapon folders.
    DIR *listing = opendir(root);
    if (listing) {
        struct dirent *entry;
        while ((entry = readdir(listing))) {
            const char *name = entry->d_name;
            if (strncmp(name, "touch_layout", 12) && strncmp(name, "touch_template_", 15)) continue;
            // Only generated flat settings files; never recurse into an arbitrary matching directory.
            if (!strstr(name, ".txt")) continue;
            char path[2048];
            snprintf(path, sizeof path, "%s/%s", root, name);
            struct stat info;
            if (!lstat(path, &info) && !S_ISDIR(info.st_mode)) remove(path);
        }
        closedir(listing);
    }
    for (int i = 0; kDirs[i]; ++i) {
        char p[1200];
        snprintf(p, sizeof p, "%s/%s", root, kDirs[i]);
        rm_rf(p, false);
    }

#ifdef __ANDROID__
    // DEV leftovers in the public Download folder (a release build reads neither file; clear them if present).
    static const char *dbg = "/storage/emulated/0/Download/ns/mhgu/debug";
    static const char *dbgf[] = { "control.txt", "env.txt", "plsnap.bin", NULL };
    for (int i = 0; dbgf[i]; ++i) {
        char p[1200];
        snprintf(p, sizeof p, "%s/%s", dbg, dbgf[i]);
        remove(p);
    }
#endif

    // Installed cheat files are resources; only their enabled-state overrides reset.
    char cheat_state[1400];
    snprintf(cheat_state, sizeof cheat_state, "%s/cheats/_off.txt", root);
    FILE *defaults = fopen(cheat_state, "w");
    if (defaults) {
        fputs("comer_rapido.txt\tComer rapido siempre (beber x1.7, carne x1.8)\n"
              "comer_rapido.txt\tBeber muy rapido (x2.5)\n", defaults);
        fclose(defaults);
    }
    remove(mark);
    SDL_Log("[format] pending reset applied: defaults restored, caches cleared; saves and game resources kept\n");
}
