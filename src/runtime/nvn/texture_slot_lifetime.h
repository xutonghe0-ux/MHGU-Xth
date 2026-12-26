// Clear every descriptor alias before freeing a texture, including textures that
// never acquired a GPU backend. Caller serializes with descriptor registration/rendering.
#pragma once
static unsigned texture_slot_remove_aliases(NvnDescPool *const *pools, unsigned count, const NvnTexture *texture) {
    unsigned removed = 0;
    for (unsigned p = 0; p < count; ++p) {
        NvnDescPool *pool = pools[p];
        if (!pool || !pool->entries) continue;
        NvnTexEntry *entries = pool->entries;
        for (int i = 0; i < pool->count; ++i) {
            if (entries[i].tex != texture) continue;
            memset(&entries[i], 0, sizeof entries[i]);
            removed++;
        }
    }
    return removed;
}
