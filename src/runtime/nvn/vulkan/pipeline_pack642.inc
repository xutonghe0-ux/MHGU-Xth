// The packer emits an open-address shader table and one shared ID per group.
static uint32_t *plist_hash642;
static uint32_t plist_hash_size642;
static uint32_t plist_hash_value642(uint64_t a, uint64_t b) {
    return (uint32_t)(a ^ (a >> 32) ^ b ^ (b >> 32));
}
static int plist_find642(const uint64_t hash[2]) {
    if (!plist_hash642) return -1;
    uint32_t at = plist_hash_value642(hash[0], hash[1]) & (plist_hash_size642 - 1);
    for (uint32_t n = 0; n < plist_hash_size642; n++, at = (at + 1) & (plist_hash_size642 - 1)) {
        uint32_t group = plist_hash642[at];
        if (!group) return -1;
        PlistShaderId *id = &plist_shader_ids[group - 1];
        if (id->chash[0] == hash[0] && id->chash[1] == hash[1]) return (int)group - 1;
    }
    return -1;
}
static bool plist_read642(FILE *f) {
    struct { char magic[8]; uint32_t ks, ps, rs, n, groups, slots; } h;
    if (fread(&h, sizeof h, 1, f) != 1 || memcmp(h.magic, "XTHPL2\0", 8)) return false;
    if (h.ks != sizeof(ShaderKey) || h.ps != sizeof(PipeKey) || h.rs != sizeof(ListRec) ||
        !h.n || h.n > 100000 || !h.groups || h.groups > h.n || h.slots < h.groups * 3 / 2 ||
        h.slots > 262144 || (h.slots & (h.slots - 1))) return false;
    PlistShaderId *ids = calloc(h.groups, sizeof *ids);
    uint32_t *table = calloc(h.slots, sizeof *table), *records = calloc(h.n, sizeof *records);
    ListRec *rows = calloc(h.n, sizeof *rows);
    uint8_t *done = calloc(h.n, 1);
    if (!ids || !table || !records || !rows || !done) goto bad;
    uint32_t total = 0;
    for (uint32_t i = 0; i < h.groups; i++) {
        if (fread(&ids[i], 24, 1, f) != 1 || ids[i].first != total || !ids[i].count || ids[i].count > h.n - total) goto bad;
        total += ids[i].count;
    }
    if (total != h.n || fread(table, sizeof *table, h.slots, f) != h.slots) goto bad;
    for (uint32_t i = 0; i < h.slots; i++) if (table[i] > h.groups) goto bad;
    for (uint32_t i = 0; i < h.groups; i++) {
        uint32_t at = plist_hash_value642(ids[i].chash[0], ids[i].chash[1]) & (h.slots - 1), steps = 0;
        while (table[at] && table[at] != i + 1 && steps++ < h.slots) at = (at + 1) & (h.slots - 1);
        if (table[at] != i + 1) goto bad;
        for (uint32_t j = 0; j < ids[i].count; j++) {
            uint32_t k = ids[i].first + j;
            rows[k].magic = LISTREC_MAGIC;
            memcpy(rows[k].chash, ids[i].chash, 16);
            if (fread(&rows[k].pad, 4, 1, f) != 1 ||
                fread(&rows[k].vkey, sizeof(ListRec) - 24, 1, f) != 1 || rows[k].k.ncolor > 8) goto bad;
            records[k] = k;
        }
    }
    if (fgetc(f) != EOF) goto bad;
    plist = rows; plist_n = (int)h.n; plist_done = done;
    plist_shader_ids = ids; plist_shader_records = records;
    plist_shader_id_count = (int)h.groups; plist_shader_record_count = (int)h.n;
    plist_hash642 = table; plist_hash_size642 = h.slots;
    LOG("[Xth] offline pipeline pack: %u keys, %u shared shader IDs, %u hash slots\n", h.n, h.groups, h.slots);
    return true;
bad:
    free(ids); free(table); free(records); free(rows); free(done);
    return false;
}
