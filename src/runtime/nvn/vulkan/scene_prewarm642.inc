// Scene IDs are published atomically by presence.c. Unknown scenes keep generic
// prewarming. Frequencies are learned from actual draws, never guessed labels.
extern int presence_scene642(void);
static uint32_t *scene_hits642, *scene_order642;
static uint64_t *scene_frame642;
static uint32_t scene_key642;
static uint64_t scene_signature642;
static bool scene_dirty642;
static const char *scene_path642(uint32_t key) {
    char leaf[64]; snprintf(leaf, sizeof leaf, "scene-%08x.bin", key);
    return vk_cache_path642(leaf);
}
typedef struct { uint32_t magic, key, count, reserved; uint64_t signature; } SceneHeader642;
void vk_scene_cache_save642(void) {
    if (!scene_dirty642 || !scene_key642 || !scene_hits642) return;
    char path[512], tmp[520];
    snprintf(path, sizeof path, "%s", scene_path642(scene_key642));
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return;
    SceneHeader642 h = {0x32534358, scene_key642, (uint32_t)plist_shader_id_count, 0, scene_signature642};
    bool ok = fwrite(&h, sizeof h, 1, f) == 1 && fwrite(scene_hits642, 4, h.count, f) == h.count;
    if (fclose(f)) ok = false;
    if (ok && !rename(tmp, path)) scene_dirty642 = false;
    else remove(tmp);
}
static uint64_t scene_priority642(uint32_t row) {
    int group = plist_find642(plist[row].chash);
    uint64_t frequency = group >= 0 ? scene_hits642[group] : 0;
    // Frequencies dominate. Blended effects and post-processing get a stable
    // secondary priority, without dropping opaque or uncommon variants.
    return (frequency << 4) + (plist[row].k.blend_on ? 4 : 0) + (!plist[row].k.depth_write ? 1 : 0);
}
static int scene_compare642(const void *a, const void *b) {
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    uint64_t sx = scene_priority642(x), sy = scene_priority642(y);
    return sx != sy ? (sx > sy ? -1 : 1) : (x < y ? -1 : x != y);
}
static void scene_select642(uint32_t key) {
    if (key == scene_key642 || !scene_hits642) return;
    vk_scene_cache_save642();
    scene_key642 = key;
    memset(scene_hits642, 0, 4 * (size_t)plist_shader_id_count);
    memset(scene_frame642, 0xff, 8 * (size_t)plist_shader_id_count);
    FILE *f = fopen(scene_path642(key), "rb");
    if (f) {
        SceneHeader642 h;
        if (fread(&h, sizeof h, 1, f) != 1 || h.magic != 0x32534358 || h.key != key ||
            h.signature != scene_signature642 || h.count != (uint32_t)plist_shader_id_count ||
            fread(scene_hits642, 4, h.count, f) != h.count || fgetc(f) != EOF)
            memset(scene_hits642, 0, 4 * (size_t)plist_shader_id_count);
        fclose(f);
    }
    scene_dirty642 = false;
    qsort(scene_order642, (size_t)plist_n, 4, scene_compare642);
    if (key) {
        f = fopen(vk_cache_path642("scene-last.bin"), "wb");
        if (f) { fwrite(&key, 4, 1, f); fclose(f); }
    }
    LOG("[Xth] scene prewarm %08x: sorted %d pipeline keys using measured shader frequencies\n", key, plist_n);
}
static void scene_init642(void) {
    if (!plist_hash642) return; // Legacy user-supplied lists retain their old path.
    scene_hits642 = calloc((size_t)plist_shader_id_count, 4);
    scene_frame642 = calloc((size_t)plist_shader_id_count, 8);
    scene_order642 = calloc((size_t)plist_n, 4);
    if (!scene_hits642 || !scene_frame642 || !scene_order642) {
        free(scene_hits642); free(scene_frame642); free(scene_order642);
        scene_hits642 = NULL; scene_frame642 = NULL; scene_order642 = NULL; return;
    }
    for (int i = 0; i < plist_n; i++) scene_order642[i] = (uint32_t)i;
    scene_signature642 = hash_words(0xcbf29ce484222325ull, plist, sizeof *plist * (size_t)plist_n);
    uint32_t key = (uint32_t)presence_scene642();
    if (!key) {
        FILE *f = fopen(vk_cache_path642("scene-last.bin"), "rb");
        if (f) { if (fread(&key, 4, 1, f) != 1) key = 0; fclose(f); }
    }
    scene_key642 = UINT32_MAX;
    scene_select642(key);
}
static void scene_tick642(void) {
    uint32_t key = (uint32_t)presence_scene642();
    if (key && scene_hits642) scene_select642(key);
}
static void scene_observe642(const Prog *p) {
    if (!scene_key642 || !scene_hits642) return;
    int group = plist_find642(p->chash);
    if (group < 0 || scene_frame642[group] == g_present_count) return;
    scene_frame642[group] = g_present_count;
    if (scene_hits642[group] < 0x0fffffff) scene_hits642[group]++;
    scene_dirty642 = true;
}

// Submit cached programs in scene order before the remaining hash-table walk.
static int scene_schedule_cached642(void) {
    if (!scene_order642) return 0;
    int scheduled = 0;
    for (int i = 0; i < plist_n; i++) {
        const ListRec *r = &plist[scene_order642[i]];
        Prog **slot = progcache_slot(prog_content_key(r->chash, &r->vkey, &r->fkey), false);
        Prog *p = slot ? *slot : NULL;
        if (!p || !p->prewarm || atomic_load(&p->state) != 3) continue;
        atomic_store(&p->state, 0);
        run_job(load_program, p);
        scheduled++;
    }
    return scheduled;
}
