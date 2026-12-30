// Virtual RomFS image (romfs.h). Layout as a real image: a 0x50-byte header, file data from 0x200 (each file
// 16-byte aligned), then the directory hash table, directory entries, file hash table and file entries. The game's
// RomFS code walks the tables itself, finding entries by hash, so their order only has to be consistent.
#include "romfs.h"

#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "arcmerge.h"
#include "rt.h"

#define EMPTY 0xFFFFFFFFu
#define DATA_START 0x200u

typedef struct Dir Dir;
typedef struct {
    char *name, *path;  // path: the host file
    char *orig;         // the game's own file, once a mod has replaced it
    uint64_t size, data_off;
    uint32_t off;
    Dir *parent;
    char *rpath;        // path inside the RomFS
    int8_t partial;     // (a mod's archive) arc_partial against the file it replaces, found ahead: 1 yes, 2 no, 0 not yet
} File;
struct Dir {
    char *name;
    Dir *parent;
    Dir **dirs;
    File **files;
    int ndirs, nfiles, cdirs, cfiles;
    uint32_t off;
};

static int by_name_dir(const void *a, const void *b) { return strcmp((*(Dir *const *)a)->name, (*(Dir *const *)b)->name); }
static int by_name_file(const void *a, const void *b) { return strcmp((*(File *const *)a)->name, (*(File *const *)b)->name); }

static void add_dir(Dir *d, Dir *c) {
    if (d->ndirs == d->cdirs) d->dirs = realloc(d->dirs, sizeof *d->dirs * (d->cdirs = d->cdirs ? d->cdirs * 2 : 8));
    d->dirs[d->ndirs++] = c;
    c->parent = d;
}
static void add_file(Dir *d, File *f) {
    if (d->nfiles == d->cfiles) d->files = realloc(d->files, sizeof *d->files * (d->cfiles = d->cfiles ? d->cfiles * 2 : 16));
    d->files[d->nfiles++] = f;
    f->parent = d;
}

// Temporary case-insensitive name index. It never changes tree/overlay order; the first match wins.
// Small directories or too few lookups keep the original scan. Allocation failure does too.
typedef struct { const char *name; int ordinal; } NameSlot751;
typedef struct { NameSlot751 *slots; size_t mask; } NameMap751;
static size_t name_key751(const char *name) {
    size_t h = 2166136261u;
    for (const unsigned char *p = (const unsigned char *)name; *p; ++p)
        h = (h ^ (unsigned char)tolower(*p)) * 16777619u;
    return h;
}
static void name_insert751(NameMap751 *map, const char *name, int ordinal) {
    if (!map->slots) return;
    size_t k = name_key751(name) & map->mask;
    while (map->slots[k].name) {
        if (!strcasecmp(map->slots[k].name, name)) return;
        k = (k + 1) & map->mask;
    }
    map->slots[k] = (NameSlot751){name, ordinal};
}
static NameMap751 name_map751(const Dir *d, bool dirs, int extra, int queries) {
    NameMap751 map = {0};
    int n = d ? (dirs ? d->ndirs : d->nfiles) : 0;
    size_t needed = (size_t)n + (size_t)extra;
    if (queries < 8 || needed < 32 || needed > SIZE_MAX / (4 * sizeof(NameSlot751))) return map;
    size_t capacity = 64;
    while (capacity < 2 * needed) capacity *= 2;
    map.slots = calloc(capacity, sizeof *map.slots);
    if (!map.slots) return map;
    map.mask = capacity - 1;
    for (int i = 0; i < n; ++i) name_insert751(&map, dirs ? d->dirs[i]->name : d->files[i]->name, i);
    return map;
}
static int name_find751(const NameMap751 *map, const Dir *d, bool dirs, const char *name) {
    if (map->slots) {
        size_t k = name_key751(name) & map->mask;
        while (map->slots[k].name) {
            if (!strcasecmp(map->slots[k].name, name)) return map->slots[k].ordinal;
            k = (k + 1) & map->mask;
        }
    } else if (d) {
        int n = dirs ? d->ndirs : d->nfiles;
        for (int i = 0; i < n; ++i)
            if (!strcasecmp(dirs ? d->dirs[i]->name : d->files[i]->name, name)) return i;
    }
    return -1;
}

// The mods' progress for the loading indicator (romfs_mods_progress): their files found while the folders are read,
// then those applied of all of them. A big mod's first start can take a while (each archive it replaces is compared
// with the game's, files nothing has read since they were unpacked), with the window showing nothing else.
enum { MODS_IDLE, MODS_READING, MODS_APPLYING };
static atomic_int g_mods_phase, g_mods_done, g_mods_total;
static int g_arcs_compared, g_arcs_merged;  // (this mod's, for the log)

bool romfs_mods_progress(int *done, int *total) {
    int phase = atomic_load(&g_mods_phase);
    if (phase == MODS_IDLE) return false;
    if (done) *done = atomic_load(&g_mods_done);
    if (total) *total = phase == MODS_APPLYING ? atomic_load(&g_mods_total) : 0;
    return true;
}

static uint64_t scan_started750;

static Dir *scan(const char *path, const char *name, int depth) {
    if (depth > 32) return NULL;
    DIR *dd = opendir(path);
    if (!dd) return NULL;
    Dir *dir = calloc(1, sizeof *dir);
    dir->name = strdup(name);
    struct dirent *e;
    while ((e = readdir(dd))) {
        if (e->d_name[0] == '.') continue;
        size_t n = strlen(path) + strlen(e->d_name) + 2;
        char *p = malloc(n);
        snprintf(p, n, "%s/%s", path, e->d_name);
        struct stat st;
        bool directory = false;
#if defined(_DIRENT_HAVE_D_TYPE) && defined(DT_DIR)
        // Known directories need no size lookup. Unknown types and symlinks keep stat's old semantics.
        directory = e->d_type == DT_DIR;
#endif
        if (!directory && stat(p, &st) != 0) { free(p); continue; }
        if (directory || S_ISDIR(st.st_mode)) {
            Dir *c = scan(p, e->d_name, depth + 1);
            free(p);
            if (c) add_dir(dir, c);
        } else if (S_ISREG(st.st_mode)) {
            File *f = calloc(1, sizeof *f);
            f->name = strdup(e->d_name), f->path = p, f->size = (uint64_t)st.st_size;
            add_file(dir, f);
            if (atomic_load(&g_mods_phase) == MODS_READING) atomic_fetch_add(&g_mods_done, 1);
        } else {
            free(p);
        }
    }
    closedir(dd);
    return dir;
}

static Dir *prepared_root;
static char *prepared_path;

static int tree_files(const Dir *d) {
    int n = d->nfiles;
    for (int i = 0; i < d->ndirs; i++) n += tree_files(d->dirs[i]);
    return n;
}

static void free_tree(Dir *d) {
    if (!d) return;
    for (int i = 0; i < d->ndirs; i++) free_tree(d->dirs[i]);
    for (int i = 0; i < d->nfiles; i++) {
        File *f = d->files[i];
        free(f->name); free(f->path); free(f->orig); free(f->rpath); free(f);
    }
    free(d->name); free(d->dirs); free(d->files); free(d);
}

int romfs_prepare_base(const char *base_dir) {
    free_tree(prepared_root);
    free(prepared_path);
    uint64_t t = plat_now_ns();
    scan_started750 = t;
    prepared_root = scan(base_dir, "", 0);
    prepared_path = prepared_root ? strdup(base_dir) : NULL;
    int n = prepared_root ? tree_files(prepared_root) : 0;
    LOG("[boot] base romfs: %d files scanned once in %.3f s\n", n, (plat_now_ns() - t) / 1e9);
    return n;
}

static bool is_arc(const char *name) {
    size_t nl = strlen(name);
    return nl > 4 && !strcasecmp(name + nl - 4, ".arc");
}

// Each archive a mod replaces is checked against the game's first (arc_partial: both entry tables). On a first start
// that's ~4 ms a file, nearly all of it the virus scanner looking at a file nothing opened before (Windows Defender,
// which remembers it after), against 0.05 ms once it has: 70 s for the HD mod's 7665 archives, one at a time. The
// checks don't depend on each other, so they're all made ahead on a few threads (the scanner takes them in parallel:
// ~10x with 16, worse again with 64), and merge() reads the answers. (Merging two mods' archives stays in order.)
typedef struct { const char *orig; File *f; } Check;
typedef struct { Check *c; int n, cap; atomic_int next; } Checks;

static void find_checks(Dir *dst, Dir *src, Checks *cs) {
    NameMap751 files = name_map751(dst, false, 0, src->nfiles);
    for (int i = 0; i < src->nfiles; i++) {
        File *f = src->files[i];
        if (!is_arc(f->name)) continue;
        int k = name_find751(&files, dst, false, f->name);
        if (k < 0) continue;
        File *d = dst->files[k];
        if (!d->orig) {
            if (cs->n == cs->cap) cs->c = realloc(cs->c, sizeof *cs->c * (cs->cap = cs->cap ? cs->cap * 2 : 256));
            cs->c[cs->n++] = (Check){d->path, f};
        }
    }
    free(files.slots);
    NameMap751 dirs = name_map751(dst, true, 0, src->ndirs);
    for (int i = 0; i < src->ndirs; i++) {
        int k = name_find751(&dirs, dst, true, src->dirs[i]->name);
        if (k >= 0) find_checks(dst->dirs[k], src->dirs[i], cs);
    }
    free(dirs.slots);
}

static void *check_thread(void *arg) {
    Checks *cs = arg;
    for (int i; (i = atomic_fetch_add(&cs->next, 1)) < cs->n;) {
        cs->c[i].f->partial = arc_partial(cs->c[i].orig, cs->c[i].f->path) ? 1 : 2;
        atomic_fetch_add(&g_mods_done, 1);  // (its file's count: merge() doesn't add it again)
    }
    return NULL;
}

static void check_ahead(Dir *dst, Dir *src) {
    Checks cs = {0};
    find_checks(dst, src, &cs);
    pthread_t th[16];
    int nt = 0;
    if (cs.n >= 32)  // (a few: not worth the threads)
        for (; nt < 16 && pthread_create(&th[nt], NULL, check_thread, &cs) == 0; nt++) {}
    check_thread(&cs);  // (this thread too, and alone when no thread could start)
    for (int i = 0; i < nt; i++) pthread_join(th[i], NULL);
    free(cs.c);
}

// overlay `src` onto `dst`: its files replace or join dst's, its folders merge. Names match in any case (a mod's
// nativenx/ is the game's nativeNX/: Windows doesn't tell them apart either); the game's own spelling stays.
static int merge(Dir *dst, Dir *src) {
    int changed = 0;
    NameMap751 files = name_map751(dst, false, src->nfiles, src->nfiles);
    for (int i = 0; i < src->nfiles; i++) {
        File *f = src->files[i];
        if (!f->partial) atomic_fetch_add(&g_mods_done, 1);
        int k = name_find751(&files, dst, false, f->name);
        if (k >= 0) {
            File *d = dst->files[k];
            char merged[1200];
            // (two mods' archives: both's changes. One with only some of the game's entries: those over the rest)
            bool arc = is_arc(f->name);
            if (arc && !d->orig) g_arcs_compared++;
            bool partial = arc && (f->partial ? f->partial != 2 : arc_partial(d->orig ? d->orig : d->path, f->path));
            if (arc && (d->orig || partial) &&
                arc_merge(d->orig ? d->orig : d->path, d->path, f->path, merged, sizeof merged)) {
                struct stat st;
                if (!stat(merged, &st)) {
                    g_arcs_merged++;
                    if (!d->orig) d->orig = strdup(d->path);
                    free(d->path);
                    d->path = strdup(merged);
                    d->size = (uint64_t)st.st_size;
                    changed++;
                    continue;
                }
            }
            if (partial) {
                LOG("[mods] partial archive could not merge, keeping %s: %s\n", d->path, f->path);
                continue;
            }
            if (!d->orig) d->orig = strdup(d->path);
            free(d->path);
            d->path = strdup(f->path);
            d->size = f->size;
        } else {
            File *n = calloc(1, sizeof *n);
            n->name = strdup(f->name), n->path = strdup(f->path), n->size = f->size;
            add_file(dst, n);
            name_insert751(&files, n->name, dst->nfiles - 1);
        }
        changed++;
    }
    free(files.slots);
    NameMap751 dirs = name_map751(dst, true, src->ndirs, src->ndirs);
    for (int i = 0; i < src->ndirs; i++) {
        Dir *s = src->dirs[i];
        int k = name_find751(&dirs, dst, true, s->name);
        if (k < 0) {
            Dir *n = calloc(1, sizeof *n);
            n->name = strdup(s->name);
            add_dir(dst, n);
            k = dst->ndirs - 1;
            name_insert751(&dirs, n->name, k);
        }
        changed += merge(dst->dirs[k], s);
    }
    free(dirs.slots);
    return changed;
}

// ---- nativeNX/partial/<folder>/<path under nativeNX>: archives a mod ships beside the game's, never in their place,
// merged over nativeNX/<path> after the mod's other files. The layout the emulators' "Partial Archives" Forge plugin
// reads (C:\MHGURecompile\partial-forge): an emulator's LayeredFS puts a mod's file in the game's place, where the
// game's own copy can't be read any more, so a partial archive at the game's path only works here. One package then
// works on both. The folders apply in alphabetical order (case ignored), as the plugin applies them; files that aren't
// archives, and archives the game hasn't, are left out (the plugin can't use them either).
//   MHGU_FORGE_PARTIAL=1  (tests) nativeNX/partial/ is left as plain files, and forge.c starts the plugin
static bool partial_folders(void) {
    const char *e = getenv("MHGU_FORGE_PARTIAL");
    return !(e && *e == '1');
}

static Dir *find_dir(const Dir *d, const char *name) {
    for (int i = 0; d && i < d->ndirs; i++)
        if (!strcasecmp(d->dirs[i]->name, name)) return d->dirs[i];
    return NULL;
}

static int by_name_dir_nocase(const void *a, const void *b) {
    return strcasecmp((*(Dir *const *)a)->name, (*(Dir *const *)b)->name);
}

// The archives of src with a file of the same name in dst kept (partial = 3), the rest dropped (counted); folders
// left empty go too. 1: something kept
static bool keep_partial(Dir *dst, Dir *src, int *dropped) {
    int k = 0;
    NameMap751 files = name_map751(dst, false, 0, src->nfiles);
    for (int i = 0; i < src->nfiles; i++) {
        File *f = src->files[i];
        bool base = is_arc(f->name) && name_find751(&files, dst, false, f->name) >= 0;
        atomic_fetch_add(&g_mods_done, 1);
        if (base) {
            f->partial = 3;
            src->files[k++] = f;
        } else {
            if (*dropped < 3) LOG("[mods] %s: left out (only archives the game has merge from nativeNX/partial/)\n", f->path);
            (*dropped)++;
            free(f->name), free(f->path), free(f);
        }
    }
    free(files.slots);
    src->nfiles = k;
    int kd = 0;
    for (int i = 0; i < src->ndirs; i++) {
        if (keep_partial(find_dir(dst, src->dirs[i]->name), src->dirs[i], dropped)) src->dirs[kd++] = src->dirs[i];
        else free_tree(src->dirs[i]);
    }
    src->ndirs = kd;
    return src->nfiles || src->ndirs;
}

// The mod's nativeNX/partial/ taken out of its tree (to apply after the rest of it), or NULL
static Dir *take_partial(Dir *mod) {
    Dir *nx = find_dir(mod, "nativeNX"), *p = find_dir(nx, "partial");
    if (!p) return NULL;
    int k = 0;
    for (int i = 0; i < nx->ndirs; i++)
        if (nx->dirs[i] != p) nx->dirs[k++] = nx->dirs[i];
    nx->ndirs = k;
    return p;
}

static void apply_partial(Dir *root, Dir *p, const char *mod) {
    Dir *nx = find_dir(root, "nativeNX");
    for (int i = 0; i < p->nfiles; i++) {
        atomic_fetch_add(&g_mods_done, 1);
        LOG("[mods] %s: left out (nativeNX/partial/ holds folders, one per mod: nativeNX/partial/<mod>/<path under "
            "nativeNX>)\n", p->files[i]->path);
    }
    if (p->ndirs) qsort(p->dirs, p->ndirs, sizeof *p->dirs, by_name_dir_nocase);
    for (int i = 0; i < p->ndirs; i++) {
        int dropped = 0;
        uint64_t t = plat_now_ns();
        int n = keep_partial(nx, p->dirs[i], &dropped) ? merge(nx, p->dirs[i]) : 0;
        LOG("[romfs] mod %s: nativeNX/partial/%s: %d archive(s) merged over the game's in %.1f s%s\n", mod,
            p->dirs[i]->name, n, (plat_now_ns() - t) / 1e9, dropped ? "; some files left out" : "");
        if (dropped > 3) LOG("[mods] (%d files left out of nativeNX/partial/%s in all)\n", dropped, p->dirs[i]->name);
    }
    free_tree(p);
}

static void sort_tree(Dir *d) {
    if (d->ndirs) qsort(d->dirs, d->ndirs, sizeof *d->dirs, by_name_dir);
    if (d->nfiles) qsort(d->files, d->nfiles, sizeof *d->files, by_name_file);
    for (int i = 0; i < d->ndirs; i++) sort_tree(d->dirs[i]);
}

typedef struct { Dir **dirs; File **files; int nd, nf, cd, cf; } Lists;
static void flatten(Dir *d, Lists *l) {
    for (int i = 0; i < d->nfiles; i++) {
        if (l->nf == l->cf) l->files = realloc(l->files, sizeof *l->files * (l->cf = l->cf ? l->cf * 2 : 256));
        l->files[l->nf++] = d->files[i];
    }
    for (int i = 0; i < d->ndirs; i++) {
        if (l->nd == l->cd) l->dirs = realloc(l->dirs, sizeof *l->dirs * (l->cd = l->cd ? l->cd * 2 : 64));
        l->dirs[l->nd++] = d->dirs[i];
    }
    for (int i = 0; i < d->ndirs; i++) flatten(d->dirs[i], l);
}

static uint32_t name_hash(uint32_t parent, const char *name) {
    uint32_t h = parent ^ 123456789u;
    for (const unsigned char *p = (const unsigned char *)name; *p; p++) h = ((h >> 5) | (h << 27)) ^ *p;
    return h;
}
static uint32_t bucket_count(uint32_t n) {
    if (n < 3) return 3;
    if (n < 19) return n | 1;
    uint32_t c = n;
    while (c % 2 == 0 || c % 3 == 0 || c % 5 == 0 || c % 7 == 0 || c % 11 == 0 || c % 13 == 0 || c % 17 == 0) c++;
    return c;
}
static uint32_t align4(uint32_t x) { return (x + 3) & ~3u; }
static uint64_t align16(uint64_t x) { return (x + 15) & ~15ull; }
static void put32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }
static void put64(uint8_t *p, uint64_t v) { memcpy(p, &v, 8); }

// ------------------------------------------------------------------ the image
// One image: the game's (romfs_*), or a DLC's (romfs_image_*: services/dlc.c)
struct RomfsImage {
    uint8_t hdr[DATA_START];
    uint8_t *tables;          // dir hash, dir meta, file hash, file meta (contiguous)
    uint64_t tables_off, tables_size, size;
    File **files;             // by data offset
    int nfiles;
    int *path_index; // main image only: file ordinal + 1, zero is empty
    size_t path_mask;
};
static RomfsImage g_main;

static void path_index751(RomfsImage *im) {
    free(im->path_index);
    im->path_index = NULL;
    im->path_mask = 0;
    if (im->nfiles <= 0 || (size_t)im->nfiles > SIZE_MAX / (4 * sizeof(int))) return;
    size_t capacity = 64;
    while (capacity < 2 * (size_t)im->nfiles) capacity *= 2;
    int *index = calloc(capacity, sizeof *index);
    if (!index) return;
    for (int i = 0; i < im->nfiles; ++i) {
        const char *name = im->files[i]->rpath;
        size_t k = name_key751(name) & (capacity - 1);
        while (index[k] && strcasecmp(im->files[index[k] - 1]->rpath, name)) k = (k + 1) & (capacity - 1);
        if (!index[k]) index[k] = i + 1; // preserve first match if two paths differ only in case
    }
    im->path_index = index;
    im->path_mask = capacity - 1;
}

static char *rel_path(File *f) {
    char *parts[40];
    int n = 0;
    for (Dir *d = f->parent; d && d->parent && n < 40; d = d->parent) parts[n++] = d->name;
    size_t len = strlen(f->name) + 1;
    for (int i = 0; i < n; i++) len += strlen(parts[i]) + 1;
    char *s = malloc(len);
    s[0] = 0;
    for (int i = n - 1; i >= 0; i--) { strcat(s, parts[i]); strcat(s, "/"); }
    strcat(s, f->name);
    return s;
}

static bool build(RomfsImage *im, const char *base_dir, const char *const *overlays, int noverlays, bool game) {
    uint64_t started = plat_now_ns();
    Dir *root = NULL;
    if (game && prepared_root) {
        if (!strcmp(base_dir, prepared_path)) root = prepared_root;
        else free_tree(prepared_root);
        prepared_root = NULL;
        free(prepared_path);
        prepared_path = NULL;
    }
    if (!root) root = scan(base_dir, "", 0);
    if (!root) { LOG("[romfs] cannot read %s\n", base_dir); return false; }
    // The game looks its files up by their exact names, and some dump tools (yuzu's) spell the top folder NativeNX:
    // the image calls it nativeNX whatever its spelling on disk (issue #147; main.c's game_files_problem catches
    // wrong capitals further in)
    for (int i = 0; i < root->ndirs; i++)
        if (!strcasecmp(root->dirs[i]->name, "nativeNX") && strcmp(root->dirs[i]->name, "nativeNX")) {
            LOG("[romfs] the game files' %s folder is used as nativeNX\n", root->dirs[i]->name);
            free(root->dirs[i]->name);
            root->dirs[i]->name = strdup("nativeNX");
        }
    // The mods' folders all read first (the indicator's total), then layered in order
    uint64_t t0 = plat_now_ns();
    if (noverlays > 64) noverlays = 64;
    Dir *ov[64];
    int found[64];
    uint64_t read_ns[64];
    if (noverlays) atomic_store(&g_mods_done, 0), atomic_store(&g_mods_phase, MODS_READING);
    for (int i = 0; i < noverlays; i++) {
        LOG("[romfs] mod %s: reading its files\n", overlays[i]);
        int before = atomic_load(&g_mods_done);
        uint64_t t = plat_now_ns();
        ov[i] = scan(overlays[i], "", 0);
        found[i] = atomic_load(&g_mods_done) - before, read_ns[i] = plat_now_ns() - t;
    }
    if (noverlays) {
        atomic_store(&g_mods_total, atomic_load(&g_mods_done));
        atomic_store(&g_mods_done, 0);
        atomic_store(&g_mods_phase, MODS_APPLYING);
    }
    for (int i = 0; i < noverlays; i++) {
        if (!ov[i]) continue;
        LOG("[romfs] mod %s: %d files found in %.1f s, applying them\n", overlays[i], found[i], read_ns[i] / 1e9);
        g_arcs_compared = g_arcs_merged = 0;
        uint64_t t = plat_now_ns();
        check_ahead(root, ov[i]);  // (after the mods before it: those it layers over)
        Dir *partial = partial_folders() ? take_partial(ov[i]) : NULL;
        int n = merge(root, ov[i]);
        if (partial) apply_partial(root, partial, overlays[i]);
        LOG("[romfs] mod %s: %d files in %.1f s (%d archive(s) checked against the game's, %d merged)\n", overlays[i],
            n, (plat_now_ns() - t) / 1e9, g_arcs_compared, g_arcs_merged);
    }
    atomic_store(&g_mods_phase, MODS_IDLE);
    uint64_t mods_ns = plat_now_ns() - t0;
    sort_tree(root);
    Lists l = {0};
    l.dirs = malloc(sizeof *l.dirs * (l.cd = 64));
    l.dirs[l.nd++] = root;
    flatten(root, &l);

    uint32_t dsize = 0, fsize = 0;
    for (int i = 0; i < l.nd; i++) l.dirs[i]->off = dsize, dsize += 0x18 + align4((uint32_t)strlen(l.dirs[i]->name));
    for (int i = 0; i < l.nf; i++) l.files[i]->off = fsize, fsize += 0x20 + align4((uint32_t)strlen(l.files[i]->name));
    uint64_t data = 0;
    for (int i = 0; i < l.nf; i++) {
        data = align16(data);
        l.files[i]->data_off = data;
        l.files[i]->rpath = rel_path(l.files[i]);
        data += l.files[i]->size;
    }
    uint32_t nbd = bucket_count((uint32_t)l.nd), nbf = bucket_count((uint32_t)l.nf);
    uint64_t dhash_off = (DATA_START + data + 3) & ~3ull;
    uint64_t dmeta_off = dhash_off + 4ull * nbd, fhash_off = dmeta_off + dsize, fmeta_off = fhash_off + 4ull * nbf;
    im->tables_off = dhash_off;
    im->tables_size = fmeta_off + fsize - dhash_off;
    im->tables = calloc(1, im->tables_size);
    uint32_t *dbuckets = (uint32_t *)im->tables, *fbuckets = (uint32_t *)(im->tables + (fhash_off - dhash_off));
    uint8_t *dtab = im->tables + (dmeta_off - dhash_off), *ftab = im->tables + (fmeta_off - dhash_off);
    for (uint32_t i = 0; i < nbd; i++) dbuckets[i] = EMPTY;
    for (uint32_t i = 0; i < nbf; i++) fbuckets[i] = EMPTY;
    for (int i = 0; i < l.nd; i++) {
        Dir *d = l.dirs[i];
        uint8_t *e = dtab + d->off;
        uint32_t parent = d->parent ? d->parent->off : 0, nl = (uint32_t)strlen(d->name);
        // flatten keeps each parent's children together: the next sibling needs no directory-wide search.
        uint32_t sib = i + 1 < l.nd && l.dirs[i + 1]->parent == d->parent ? l.dirs[i + 1]->off : EMPTY;
        uint32_t h = name_hash(parent, d->name) % nbd;
        put32(e, parent);
        put32(e + 4, sib);
        put32(e + 8, d->ndirs ? d->dirs[0]->off : EMPTY);
        put32(e + 12, d->nfiles ? d->files[0]->off : EMPTY);
        put32(e + 16, dbuckets[h]);
        put32(e + 20, nl);
        memcpy(e + 0x18, d->name, nl);
        dbuckets[h] = d->off;
    }
    for (int i = 0; i < l.nf; i++) {
        File *f = l.files[i];
        uint8_t *e = ftab + f->off;
        uint32_t nl = (uint32_t)strlen(f->name);
        uint32_t sib = i + 1 < l.nf && l.files[i + 1]->parent == f->parent ? l.files[i + 1]->off : EMPTY;
        uint32_t h = name_hash(f->parent->off, f->name) % nbf;
        put32(e, f->parent->off);
        put32(e + 4, sib);
        put64(e + 8, f->data_off);
        put64(e + 16, f->size);
        put32(e + 24, fbuckets[h]);
        put32(e + 28, nl);
        memcpy(e + 0x20, f->name, nl);
        fbuckets[h] = f->off;
    }
    uint64_t hv[10] = {0x50, dhash_off, 4ull * nbd, dmeta_off, dsize, fhash_off, 4ull * nbf, fmeta_off, fsize, DATA_START};
    memcpy(im->hdr, hv, sizeof hv);
    im->size = fmeta_off + fsize;
    im->files = l.files;  // (flatten order is data order)
    im->nfiles = l.nf;
    if (game) {
        path_index751(im);
        LOG("[boot] RomFS path index: %d entries, %.2f MiB metadata\n", im->path_index ? im->nfiles : 0,
            im->path_index ? (double)(im->path_mask + 1) * sizeof(int) / 1048576.0 : 0);
    }
    free(l.dirs);
    LOG("[romfs] %d files, %d folders, image %.1f GB\n", l.nf, l.nd, im->size / 1e9);
    LOG("[boot] romfs image ready in %.3f s (mods %.3f s)\n", (plat_now_ns() - started) / 1e9, mods_ns / 1e9);
    // (version 1.4.0's is 12.3 GB. A copy cut short, with every file there but some of them empty, starts and then fails in
    // ways that look like the port's: seen as a black picture and a call to nothing)
    if (im->size < 12000000000ull) LOG("[romfs] WARNING: smaller than the game's 12.3 GB: some files are probably incomplete\n");
    return true;
}

bool romfs_open(const char *base_dir, const char *const *overlays, int noverlays) {
    return build(&g_main, base_dir, overlays, noverlays, true);
}

RomfsImage *romfs_image_open(const char *dir) {
    RomfsImage *im = calloc(1, sizeof *im);
    if (!build(im, dir, NULL, 0, false)) { free(im); return NULL; }
    return im;
}

uint64_t romfs_size(void) { return g_main.size; }
uint64_t romfs_image_size(const RomfsImage *im) { return im->size; }

// ---- bounded host descriptor cache. Pinned entries cannot be closed by another reader.
// No new workers: existing callers may finish independent positioned reads concurrently.
#define FDC 64
#define FDC_HINTS 256
static struct { File *f; int fd; unsigned pins; uint64_t used; } fdc[FDC];
static unsigned char fdc_hint[FDC_HINTS]; // slot + 1; every hint is checked against its File pointer
static uint64_t fdc_clock;
static unsigned fdc_waiters;
static pthread_mutex_t fdc_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t fdc_ready = PTHREAD_COND_INITIALIZER;
typedef struct {
    uint64_t calls, bytes, hits, opens, evictions, retries, errors, samples, wait_ns, io_ns;
} ReadStats750;
static ReadStats750 read_stats750;

static int64_t read_file(File *f, uint8_t *dst, uint64_t off, uint64_t n) {
    // Sample clocks, rather than logging or timing every read. Counts are protected by the cache lock.
    static _Thread_local unsigned sample_clock;
    bool sample = (++sample_clock & 127u) == 1;
    uint64_t t0 = sample ? plat_now_ns() : 0;
    uintptr_t key = (uintptr_t)f >> 4;
    unsigned hint = (unsigned)(key ^ (key >> 8) ^ (key >> 16)) & (FDC_HINTS - 1);
    pthread_mutex_lock(&fdc_lock);
    int slot = (int)fdc_hint[hint] - 1;
    if (slot < 0 || fdc[slot].f != f) slot = -1;
    if (slot < 0) {
        for (;;) {
            int oldest = -1;
            for (int i = 0; i < FDC; i++) {
                if (fdc[i].f == f) { slot = i; break; }
                if (!fdc[i].pins && (oldest < 0 || fdc[i].used < fdc[oldest].used)) oldest = i;
            }
            if (slot >= 0) break;
            if (oldest >= 0) { slot = oldest; break; }
            ++fdc_waiters;
            pthread_cond_wait(&fdc_ready, &fdc_lock);
            --fdc_waiters;
            // Another waiter may have installed this same file while this caller slept.
        }
    }
    bool hit = fdc[slot].f == f && fdc[slot].fd >= 0;
    if (!hit) {
        if (fdc[slot].f && fdc[slot].fd >= 0) {
            close(fdc[slot].fd);
            ++read_stats750.evictions;
        }
        fdc[slot].f = f;
        fdc[slot].fd = open(f->path, O_RDONLY | O_BINARY);
        ++read_stats750.opens;
        if (fdc[slot].fd < 0) LOG("[romfs] cannot open %s\n", f->path);
    }
    fdc_hint[hint] = (unsigned char)(slot + 1);
    fdc[slot].used = ++fdc_clock;
    ++fdc[slot].pins;
    int fd = fdc[slot].fd;
    pthread_mutex_unlock(&fdc_lock);
    uint64_t t1 = sample ? plat_now_ns() : 0;
    int64_t got = -1;
    unsigned retries = 0;
    if (fd >= 0) {
        for (int attempt = 0; attempt < 4; ++attempt) {
            got = plat_pread(fd, dst, n, (off_t)off);
            if (got == (int64_t)n) break;
            if (attempt < 3) ++retries;
        }
        if (got != (int64_t)n) LOG("[romfs] short read %lld/%llu: %s\n",
                                  (long long)got, (unsigned long long)n, f->path);
    }
    uint64_t t2 = sample ? plat_now_ns() : 0;
    pthread_mutex_lock(&fdc_lock);
    --fdc[slot].pins;
    if (!fdc[slot].pins && fdc_waiters) pthread_cond_signal(&fdc_ready);
    ++read_stats750.calls;
    if (hit) ++read_stats750.hits;
    if (got > 0) read_stats750.bytes += (uint64_t)got;
    read_stats750.retries += retries;
    if (got != (int64_t)n) ++read_stats750.errors;
    if (sample) {
        ++read_stats750.samples;
        read_stats750.wait_ns += t1 - t0; // cache lookup/open/wait, not just mutex contention
        read_stats750.io_ns += t2 - t1;
    }
    pthread_mutex_unlock(&fdc_lock);
    return got;
}

// Render-thread observations only; durations cover the visible loading backdrop, not the whole game loader.
static uint64_t loading_first750, loading_last750;
static ReadStats750 reported750;
static bool first_scene750;
void romfs_trace_loading_seen(uint64_t now) {
    if (!loading_first750) loading_first750 = now;
    loading_last750 = now;
}
static void trace_report750(const char *event, uint64_t now, uint64_t visible_ns, int scene) {
    pthread_mutex_lock(&fdc_lock);
    ReadStats750 current = read_stats750;
    pthread_mutex_unlock(&fdc_lock);
    uint64_t calls = current.calls - reported750.calls, samples = current.samples - reported750.samples;
    LOG("[load750] %s scene=%08x visible=%.3fs since_romfs_scan=%.3fs "
        "io_since_previous_report: calls=%llu MiB=%.2f hit=%.1f%% opens=%llu evictions=%llu retries=%llu errors=%llu "
        "samples=%llu cache_avg_us=%.1f pread_avg_us=%.1f\n",
        event, (unsigned)scene, visible_ns / 1e9, scan_started750 ? (now - scan_started750) / 1e9 : 0,
        (unsigned long long)calls, (current.bytes - reported750.bytes) / 1048576.0,
        calls ? 100.0 * (current.hits - reported750.hits) / calls : 0,
        (unsigned long long)(current.opens - reported750.opens),
        (unsigned long long)(current.evictions - reported750.evictions),
        (unsigned long long)(current.retries - reported750.retries),
        (unsigned long long)(current.errors - reported750.errors), (unsigned long long)samples,
        samples ? (current.wait_ns - reported750.wait_ns) / (samples * 1000.0) : 0,
        samples ? (current.io_ns - reported750.io_ns) / (samples * 1000.0) : 0);
    reported750 = current;
}
void romfs_trace_tick(uint64_t now, int scene) {
    if (loading_first750 && now >= loading_last750 && now - loading_last750 >= 300000000ull) {
        trace_report750("visual-loading-ended", now, loading_last750 - loading_first750, scene);
        loading_first750 = loading_last750 = 0;
    }
    if (!first_scene750 && scene > 0) {
        first_scene750 = true;
        trace_report750("first-confirmed-scene", now, 0, scene);
    }
}

static int file_at(const RomfsImage *im, uint64_t rel) {  // index of the file whose padded data range holds rel, or -1
    static _Thread_local const RomfsImage *last_image;
    static _Thread_local int last_file = -1;
    if (last_image == im && last_file >= 0 && last_file < im->nfiles &&
        rel >= im->files[last_file]->data_off &&
        (last_file + 1 == im->nfiles || rel < im->files[last_file + 1]->data_off)) return last_file;
    int lo = 0, hi = im->nfiles - 1, best = -1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (im->files[mid]->data_off <= rel) { best = mid; lo = mid + 1; }
        else hi = mid - 1;
    }
    last_image = im;
    last_file = best;
    return best;
}

const char *romfs_file_at(uint64_t off) {
    if (off < DATA_START) return NULL;
    int i = file_at(&g_main, off - DATA_START);
    return i >= 0 && off - DATA_START < g_main.files[i]->data_off + g_main.files[i]->size ? g_main.files[i]->rpath : NULL;
}

const char *romfs_host_path(const char *rpath) {
    while (*rpath == '/') rpath++;
    if (g_main.path_index) {
        size_t k = name_key751(rpath) & g_main.path_mask;
        while (g_main.path_index[k]) {
            File *f = g_main.files[g_main.path_index[k] - 1];
            if (!strcasecmp(f->rpath, rpath)) return f->path;
            k = (k + 1) & g_main.path_mask;
        }
        return NULL;
    }
    for (int i = 0; i < g_main.nfiles; i++)
        if (!strcasecmp(g_main.files[i]->rpath, rpath)) return g_main.files[i]->path;
    return NULL;
}

uint64_t romfs_image_read(const RomfsImage *im, uint8_t *dst, uint64_t off, uint64_t size) {
    if (off >= im->size) return 0;
    if (off + size > im->size) size = im->size - off;
    uint64_t done = 0;
    while (done < size) {
        uint64_t o = off + done, n = size - done;
        if (o < DATA_START) {  // header
            if (n > DATA_START - o) n = DATA_START - o;
            memcpy(dst + done, im->hdr + o, n);
        } else if (o >= im->tables_off) {  // tables
            memcpy(dst + done, im->tables + (o - im->tables_off), n);
        } else {  // file data (and the padding between files)
            if (o + n > im->tables_off) n = im->tables_off - o;
            uint64_t rel = o - DATA_START;
            int i = file_at(im, rel);
            File *f = i >= 0 ? im->files[i] : NULL;
            if (f && rel < f->data_off + f->size) {
                uint64_t in = rel - f->data_off, avail = f->size - in;
                if (n > avail) n = avail;
                int64_t r = read_file(f, dst + done, in, n);
                if (r < 0) r = 0;
                if ((uint64_t)r < n) memset(dst + done + r, 0, n - r);
            } else {  // padding up to the next file
                uint64_t next = i + 1 < im->nfiles ? im->files[i + 1]->data_off : im->tables_off - DATA_START;
                if (n > next - rel) n = next - rel;
                memset(dst + done, 0, n);
            }
        }
        done += n;
    }
    return done;
}

uint64_t romfs_read(uint8_t *dst, uint64_t off, uint64_t size) { return romfs_image_read(&g_main, dst, off, size); }

static int romfs_prefix(const char *dir, char *out, size_t n) {
    if (!dir) dir = "";
    while (*dir == '/') dir++;
    size_t l = strlen(dir);
    if (l >= n - 1) return -1;
    memcpy(out, dir, l);
    out[l] = 0;
    if (l && out[l - 1] != '/') { out[l] = '/'; out[l + 1] = 0; l++; }
    return (int)l;
}
int romfs_list_count(const char *dir) {
    char pref[256];
    int pl = romfs_prefix(dir, pref, sizeof pref);
    if (pl < 0) return 0;
    int n = 0;
    for (int i = 0; i < g_main.nfiles; i++)
        if (!pl || !strncasecmp(g_main.files[i]->rpath, pref, (size_t)pl)) n++;
    return n;
}
int romfs_list_at(const char *dir, int index, char *out, int outsz) {
    if (!out || outsz < 2 || index < 0) return 0;
    char pref[256];
    int pl = romfs_prefix(dir, pref, sizeof pref);
    if (pl < 0) return 0;
    // Sequential SDK/Lua enumeration resumes after the previous result rather than rescanning its prefix.
    // Thread-local state needs no locks or file-list allocations. Random/backward requests safely restart.
    static _Thread_local struct {
        File **files;
        int count, ordinal, position;
        char prefix[256];
        bool valid;
    } cursor;
    int n = 0, begin = 0;
    if (cursor.valid && cursor.files == g_main.files && cursor.count == g_main.nfiles &&
        !strcmp(cursor.prefix, pref) && index >= cursor.ordinal) {
        if (index == cursor.ordinal) {
            snprintf(out, (size_t)outsz, "%s", g_main.files[cursor.position]->rpath);
            return 1;
        }
        n = cursor.ordinal + 1;
        begin = cursor.position + 1;
    }
    for (int i = begin; i < g_main.nfiles; i++)
        if (!pl || !strncasecmp(g_main.files[i]->rpath, pref, (size_t)pl)) {
            if (n++ == index) {
                cursor.files = g_main.files; cursor.count = g_main.nfiles;
                cursor.ordinal = index; cursor.position = i; cursor.valid = true;
                memcpy(cursor.prefix, pref, (size_t)pl + 1);
                snprintf(out, (size_t)outsz, "%s", g_main.files[i]->rpath);
                return 1;
            }
        }
    return 0;
}

