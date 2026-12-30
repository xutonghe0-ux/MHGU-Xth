typedef struct {
    uint32_t enemy, id, action;
    uint64_t due;
} Roar689;

static bool tigrex689(uint32_t hunter) {
    static Roar689 prev[10];
    static uint32_t owner, area;
    Roar689 next[10] = {0};
    uint32_t list = hunter ? LD32(0x1a51fe0u) : 0;
    unsigned zone = hunter ? LD8(hunter + 0x1054) : 0;
    uint64_t now = plat_now_ns();
    bool play = false;
    if (sane(list)) for (unsigned i=0; i<10; ++i) {
        uint32_t en = LD32(list + 0x1c + i*4);
        // em032_00 only. Network IDs are assigned per quest.
        if (!sane(en) || LD8(en+0x1054)!=zone || LD16(en+46576)!=32) continue;
        uint32_t info = LD32(en+0x1428);
        if (!sane(info)) continue;
        unsigned id = LD16(info+0x1b6);
        if (id>=10000) continue;
        Roar689 *s = &next[i];
        s->enemy=en;
        s->id=id;
        s->action=LD32(en+0x73e0);
        if (owner!=hunter || area!=zone || s->action!=0x401) continue;
        for (unsigned j=0; j<10; ++j) {
            Roar689 old=prev[j];
            if (old.enemy!=en || old.id!=id) continue;
            // Marked 17095 ms, entry at 15534.279 ms. Ignore mid-action spawns.
            if (old.action!=0x401) s->due=now+1560721000ull;
            else s->due=old.due;
            if (s->due && now>=s->due) {
                if (now-s->due<150000000ull) play=true;
                s->due=0;
            }
            break;
        }
    }
    for (unsigned i=0; i<10; ++i) prev[i]=next[i];
    owner=hunter;
    area=zone;
    return play;
}
