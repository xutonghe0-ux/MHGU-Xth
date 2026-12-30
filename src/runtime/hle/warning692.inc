// Game thread producer. 17767.414 GP transition - 17095 cue, at 60 ticks/s.
// 0x27dc2c -> 0x368be8: two attack records; 0x36919c advances their clocks.
#define LEAD692 40.34484f
typedef struct {
    unsigned serial;
    bool live, sent, observed, predicted;
} Attack692;
typedef struct {
    unsigned en,info,species,action,id;
    float age;
    bool complete;
    Attack692 ch[2];
} Enemy692;
typedef struct {
    unsigned species,action,channel,count;
    float onset;
} Timing692;
static Timing692 timing692[2048];
static _Atomic uint64_t pending692;

bool warning_take692(void) {
    uint64_t stamp=atomic_exchange(&pending692,0);
    return stamp && plat_now_ns()-stamp<50000000ull;
}
static bool valid692(unsigned p) { return p>=0x08000000u && p<0xf0000000u && !(p&3); }

static bool attack692(Enemy692 *e,unsigned k,float step) {
    Attack692 *a=&e->ch[k];
    unsigned p=e->info+2456+184*k;
    bool live=LD8(p+5)==1 && LD32(p+12)==e->en && LDF(p+96)>0;
    unsigned serial=LD16(p+52);
    Timing692 *t=&timing692[((e->species*2654435761u ^ e->action*2246822519u)>>22)*2+k];
    bool match=t->count && t->species==e->species && t->action==e->action && t->channel==k;
    if (!live) {
        a->live=false;
        // For late registrations, predict only the first event after two consistent observations.
        if (e->complete && !a->observed && !a->predicted && match && t->count>=2 &&
            e->age+LEAD692>=t->onset && e->age+LEAD692<t->onset+step+0.1f) {
            a->predicted=true;
            return true;
        }
        return false;
    }
    bool fresh=!a->live || serial!=a->serial;
    if (fresh) {
        a->sent=a->predicted && !a->observed;
        a->serial=serial;
        a->live=true;
    }
    float rate=(LD8(p+49)&2)?LDF(e->en+1292):1.f;
    if (!(rate>0 && rate<20)) return false;
    float left=LDF(p+92)/rate;
    if (!(left>=0 && left<3600)) return false;
    if (!a->observed) {
        a->observed=true;
        float onset=e->age+left;
        if (e->complete && onset>=LEAD692 && onset<600 && e->age>0) {
            float diff=onset-t->onset;
            if (!match || diff>2 || diff< -2) {
                t->species=e->species; t->action=e->action; t->channel=k;
                t->count=1; t->onset=onset;
            } else {
                t->onset+=diff*0.5f;
                t->count=2;
            }
        }
    }
    if (a->sent || left>LEAD692) return false;
    a->sent=true;
    // Never start a 451 ms waveform on contact or with insufficient lead.
    return left>=LEAD692-3.f;
}

static void warning_sample692(unsigned pl,float step) {
    static Enemy692 prev[10];
    static unsigned owner,area;
    Enemy692 next[10]={0};
    unsigned list=LD32(0x1a51fe0u),zone=LD8(pl+0x1054);
    bool fire=false;
    if (!(step>0 && step<=6)) return;
    if (valid692(list)) for(unsigned i=0;i<10;i++){
        unsigned en=LD32(list+0x1c+4*i);
        if (!valid692(en) || LD8(en+0x1054)!=zone) continue;
        unsigned info=LD32(en+0x1428);
        if (!valid692(info)) continue;
        unsigned id=LD16(info+438),sp=LD16(en+46576),act=LD32(en+0x73e0);
        if (id==65535) continue;
        Enemy692 *e=&next[i];
        e->en=en; e->info=info; e->species=sp; e->action=act; e->id=id;
        if (owner==pl && area==zone) for(unsigned j=0;j<10;j++){
            Enemy692 *old=&prev[j];
            if(old->en!=en || old->info!=info || old->id!=id || old->species!=sp) continue;
            if(old->action==act){ *e=*old; e->age+=step; }
            else {
                e->complete=true;
                // An attack still active across an action transition is not a new registration.
                for(unsigned k=0;k<2;k++) if(old->ch[k].live){
                    unsigned p=info+2456+184*k;
                    if(LD8(p+5) && LD16(p+52)==old->ch[k].serial) e->ch[k]=old->ch[k];
                }
            }
            break;
        }
        if(sp==32 && act==0x401) continue; // exact fix691 replay remains authoritative
        for(unsigned k=0;k<2;k++) if(attack692(e,k,step)) fire=true;
    }
    for(unsigned i=0;i<10;i++) prev[i]=next[i];
    owner=pl; area=zone;
    if(fire) atomic_store(&pending692,plat_now_ns());
}



