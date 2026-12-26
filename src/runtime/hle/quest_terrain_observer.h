// Passive terrain ownership observations. Never calls a game operation itself.
// Observer epoch counts intercepted rebuilds; it is not a native resource generation.
static pthread_mutex_t terrain_observer_lock=PTHREAD_MUTEX_INITIALIZER;
static uint32_t terrain_observer_owner;
static unsigned terrain_observer_epoch,terrain_observer_samples;
static uint32_t terrain_observer_last=~0u;
static void terrain_observer_sample(const char *event,uint32_t loader,unsigned force){
    pthread_mutex_lock(&terrain_observer_lock);
    uint32_t owner=terrain_observer_owner,control=LD32(0x1a8ca48u),cm=LD32(0x23270e0u);
    if(!trace_pointer(owner,340)||!trace_pointer(control,80)||!trace_pointer(cm,204))goto done;
    unsigned map=LD8(control+72),area=LD8(control+73),target=LD8(control+74);
    unsigned phase=trace_pointer(loader,8)?LD8(loader+5):255;
    uint32_t key=map|(area<<8)|(target<<16)|(phase<<24);
    if(!force&&key==terrain_observer_last)goto done;
    terrain_observer_last=key;
    if(terrain_observer_samples++>=256)goto done;
    unsigned count=LD32(cm+188);uint32_t table=LD32(cm+200);
    LOG("[terrain255] sample event=%s observer_epoch=%u map=%u area=%u target=%u load_phase=%u owner=%08x collision=%08x count=%u; read_only no_ready_claim\n",event,terrain_observer_epoch,map,area,target,phase,owner,cm,count);
    if(count>4096||!trace_pointer(table,count*4))goto done;
    // Five resource families populate per-area handles in the original manager.
    const unsigned bases[]={28,184,32,188,36};
    for(unsigned slot=0;slot<13;slot++){
        if(!force&&slot!=area&&slot!=target)continue;
        for(unsigned family=0;family<5;family++){
            uint32_t id=LD32(owner+bases[family]+slot*12);
            if(id==~0u||id>=count)continue;
            uint32_t obj=LD32(table+id*4);
            if(!trace_pointer(obj,112))continue;
            uint32_t resource=LD32(obj+84),node=LD32(obj+40);
            unsigned valid=trace_pointer(resource,112);
            LOG("[terrain255] row epoch=%u slot=%u family=%u id=%u object=%08x object_area=%u active=%u kind=%u refs=%u resource=%08x flags=%08x node=%08x partition=%d children=%u; metadata_only\n",terrain_observer_epoch,slot,family,id,obj,LD8(obj+24),LD8(obj+5),LD32(obj+16),LD32(obj+32),resource,valid?LD32(resource+80):~0u,node,(int32_t)LD32(obj+36),LD32(obj+92));
        }
    }
done:
    pthread_mutex_unlock(&terrain_observer_lock);
}
static void terrain_observer_build(Cpu*c){
    uint32_t owner=c->r[0];
    fnhook_call_next(c,0x6ff9dcu);
    pthread_mutex_lock(&terrain_observer_lock);
    terrain_observer_owner=owner;++terrain_observer_epoch;terrain_observer_last=~0u;
    pthread_mutex_unlock(&terrain_observer_lock);
    terrain_observer_sample("terrain_built",0,1);
}
static void terrain_observer_clear(Cpu*c){
    terrain_observer_sample("before_terrain_clear",0,1);
    fnhook_call_next(c,0x6ffd74u);
    terrain_observer_sample("after_terrain_clear",0,1);
    pthread_mutex_lock(&terrain_observer_lock);
    terrain_observer_owner=0;terrain_observer_last=~0u;
    pthread_mutex_unlock(&terrain_observer_lock);
}
static void terrain_observer_install(void){
    int a=fnhook_set_outer(0x6ff9dcu,hle_register("terrain_observer_build",terrain_observer_build));
    int b=fnhook_set_outer(0x6ffd74u,hle_register("terrain_observer_clear",terrain_observer_clear));
    LOG("[terrain255] installed build=%d clear=%d; passive observations only\n",a,b);
}
