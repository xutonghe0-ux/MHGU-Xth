// Xth passive work-queue correlation. No pause, guest writes, or extra guest calls.
// A match is evidence for these hooks only, never proof that all writers stopped.
#define WORK256_CAP 256u
typedef struct {
    uint64_t serial,native_id,submit_thread;
    uint32_t owner,target,arg;
    unsigned entered,finished,returned;
} Work256Row;
static pthread_mutex_t work256_lock=PTHREAD_MUTEX_INITIALIZER;
static atomic_int work256_requested,work256_on;
static Work256Row work256_rows[WORK256_CAP];
static unsigned work256_session,work256_used,work256_overflow,work256_details;
static unsigned work256_submits,work256_returns,work256_early,work256_ambiguous,work256_unmatched;
static unsigned work256_callbacks[3],work256_completed[3],work256_active[3];
static unsigned work256_frame_depth,work256_frames,work256_network[3],work256_hooks;
static uint64_t work256_serial,work256_until,work256_next;

void quest_work_observer_request(void){atomic_store(&work256_requested,1);}
static uint64_t work256_thread(const Cpu*c){return (uint64_t)(uintptr_t)c->thread;}
static unsigned work256_kind(uint32_t target){
    return target==0x5daf88u?0:target==0xc29120u?1:target==0xe78a7cu?2:3;
}
static void work256_end_locked(const char*reason){
    LOG("[work256] end session=%u reason=%s frames=%u submits=%u submit_returns=%u early_callbacks=%u ambiguous=%u unmatched=%u table_overflow=%u details=%u callbacks=%u,%u,%u finished=%u,%u,%u active=%u,%u,%u net=%u,%u,%u; passive_only no_freeze_no_admission\n",
        work256_session,reason,work256_frames,work256_submits,work256_returns,work256_early,work256_ambiguous,work256_unmatched,work256_overflow,work256_details,work256_callbacks[0],work256_callbacks[1],work256_callbacks[2],work256_completed[0],work256_completed[1],work256_completed[2],work256_active[0],work256_active[1],work256_active[2],work256_network[0],work256_network[1],work256_network[2]);
    atomic_store(&work256_on,0);
}
static int work256_live_locked(void){
    if(!atomic_load(&work256_on))return 0;
    if(plat_now_ns()>=work256_until){work256_end_locked("40s_window_complete");return 0;}
    return 1;
}
static void work256_note_network(unsigned kind){
    if(!atomic_load(&work256_on)||kind>2)return;
    pthread_mutex_lock(&work256_lock);
    if(work256_live_locked())++work256_network[kind];
    pthread_mutex_unlock(&work256_lock);
}
static void work256_frame(Cpu*c){
    uint32_t sys=c->r[0];unsigned session=0;
    pthread_mutex_lock(&work256_lock);
    if(atomic_exchange(&work256_requested,0)){
        if(atomic_load(&work256_on))work256_end_locked("user_stopped_observation");
        else if(work256_hooks!=63u)LOG("[work256] refused hooks=%02x expected=3f; no guest change\n",work256_hooks);
        else {
            memset(work256_rows,0,sizeof work256_rows);memset(work256_callbacks,0,sizeof work256_callbacks);memset(work256_completed,0,sizeof work256_completed);memset(work256_active,0,sizeof work256_active);memset(work256_network,0,sizeof work256_network);
            work256_used=work256_overflow=work256_details=work256_submits=work256_returns=work256_early=work256_ambiguous=work256_unmatched=work256_frame_depth=work256_frames=0;
            ++work256_session;work256_until=plat_now_ns()+40000000000ull;work256_next=0;atomic_store(&work256_on,1);
            LOG("[work256] begin session=%u thread=%llx duration=40; existing_jobs_may_precede_window=1 no_pause no_guest_writes\n",work256_session,(unsigned long long)work256_thread(c));
        }
    }
    if(work256_live_locked()){
        session=work256_session;++work256_frames;++work256_frame_depth;
        uint64_t now=plat_now_ns();
        if(now>=work256_next){
            work256_next=now+1000000000ull;
            uint32_t q=LD32(0x1a8ad90u),gc=LD32(0x1a8ca48u);
            unsigned valid=trace_pointer(sys,176),qvalid=trace_pointer(q,6000),gvalid=trace_pointer(gc,176);
            uint64_t submitted=0,taken=0;
            if(valid){submitted=(uint64_t)LD32(sys+160)|((uint64_t)LD32(sys+164)<<32);taken=(uint64_t)LD32(sys+168)|((uint64_t)LD32(sys+172)<<32);}
            LOG("[work256] sample session=%u t=%llu thread=%llx frames=%u frame_depth=%u callbacks=%u,%u,%u finished=%u,%u,%u active=%u,%u,%u net=%u,%u,%u native_submitted=%llu native_taken=%llu sys_valid=%u pause=%u quest=%u timer=%u town=%u area=%u rng0=%08x; counters_not_completion_proof\n",
                session,(unsigned long long)now,(unsigned long long)work256_thread(c),work256_frames,work256_frame_depth,work256_callbacks[0],work256_callbacks[1],work256_callbacks[2],work256_completed[0],work256_completed[1],work256_completed[2],work256_active[0],work256_active[1],work256_active[2],work256_network[0],work256_network[1],work256_network[2],(unsigned long long)submitted,(unsigned long long)taken,valid,valid?LD8(sys+100):255,qvalid?LD32(q+224):0,qvalid?LD32(q+28):0,gvalid?LD8(gc+76):255,gvalid?LD8(gc+73):255,gvalid?LD32(gc+32):0);
        }
    }
    pthread_mutex_unlock(&work256_lock);
    fnhook_call_next(c,0x5da8fcu);
    if(session){pthread_mutex_lock(&work256_lock);if(session==work256_session&&atomic_load(&work256_on)){if(work256_frame_depth)--work256_frame_depth;work256_live_locked();}pthread_mutex_unlock(&work256_lock);}
}
static void work256_submit(Cpu*c){
    if(!atomic_load(&work256_on)){fnhook_call_next(c,0xda67b4u);return;}
    uint32_t owner=c->r[1],target=c->r[2],mode=c->r[3],arg=0,caller=c->r[14];unsigned session=0,index=WORK256_CAP;
    int stack_ok=trace_pointer(c->r[13],4);if(stack_ok)arg=LD32(c->r[13]);
    pthread_mutex_lock(&work256_lock);
    if(work256_live_locked()){
        session=work256_session;++work256_submits;
        // Reuse only fully observed records; an early finished callback still
        // needs its original submit return before the record may be reused.
        for(unsigned i=0;i<WORK256_CAP;i++)if(!work256_rows[i].serial||(work256_rows[i].returned&&work256_rows[i].finished)){index=i;break;}
        if(index<WORK256_CAP&&stack_ok&&!mode){
            Work256Row*r=&work256_rows[index];memset(r,0,sizeof*r);r->serial=++work256_serial;r->owner=owner;r->target=target;r->arg=arg;r->submit_thread=work256_thread(c);if(work256_used<WORK256_CAP)++work256_used;
        }else{++work256_overflow;index=WORK256_CAP;}
        if(work256_details<384){++work256_details;LOG("[work256] submit session=%u thread=%llx caller=%08x owner=%08x target=%08x arg=%08x mode=%u stack_ok=%d tracked=%d\n",session,(unsigned long long)work256_thread(c),caller,owner,target,arg,mode,stack_ok,index<WORK256_CAP);}
    }
    uint64_t serial=index<WORK256_CAP?work256_rows[index].serial:0;
    pthread_mutex_unlock(&work256_lock);
    fnhook_call_next(c,0xda67b4u);
    uint64_t native_id=(uint64_t)c->r[0]|((uint64_t)c->r[1]<<32);
    pthread_mutex_lock(&work256_lock);
    if(session&&session==work256_session&&work256_live_locked()){
        ++work256_returns;
        if(index<WORK256_CAP&&work256_rows[index].serial==serial){Work256Row*r=&work256_rows[index];r->native_id=native_id;r->returned=1;if(work256_details<384){++work256_details;LOG("[work256] returned session=%u serial=%llu native_id=%llu early_entered=%u early_finished=%u\n",session,(unsigned long long)serial,(unsigned long long)native_id,r->entered,r->finished);}}
    }
    pthread_mutex_unlock(&work256_lock);
}
static void work256_callback(Cpu*c,uint32_t address){
    if(!atomic_load(&work256_on)){fnhook_call_next(c,address);return;}
    unsigned kind=work256_kind(address),session=0,index=WORK256_CAP;uint64_t serial=0;
    uint32_t owner=c->r[0],arg=c->r[1],caller=c->r[14];
    pthread_mutex_lock(&work256_lock);
    if(work256_live_locked()&&kind<3){
        session=work256_session;++work256_callbacks[kind];++work256_active[kind];
        // Normal two-argument ring callback. Other direct invocation paths are
        // observed but must not consume a queued record with similar arguments.
        unsigned matches=0;
        if(caller==0xda69fcu)for(unsigned i=0;i<WORK256_CAP;i++){
            Work256Row*r=&work256_rows[i];
            if(r->serial&&!r->entered&&r->owner==owner&&r->target==address&&r->arg==arg){++matches;index=i;}
        }
        if(matches==1){Work256Row*r=&work256_rows[index];r->entered=1;serial=r->serial;if(!r->returned)++work256_early;}
        else{if(matches>1)++work256_ambiguous;else ++work256_unmatched;index=WORK256_CAP;}
        if(work256_details<384){++work256_details;LOG("[work256] callback_begin session=%u thread=%llx target=%08x caller=%08x owner=%08x arg=%08x candidates=%u serial=%llu frame_depth=%u\n",session,(unsigned long long)work256_thread(c),address,caller,owner,arg,matches,(unsigned long long)serial,work256_frame_depth);}
    }
    pthread_mutex_unlock(&work256_lock);
    fnhook_call_next(c,address);
    if(session){pthread_mutex_lock(&work256_lock);if(session==work256_session&&work256_live_locked()){
        ++work256_completed[kind];if(work256_active[kind])--work256_active[kind];
        if(index<WORK256_CAP&&work256_rows[index].serial==serial)work256_rows[index].finished=1;
        if(work256_details<384){++work256_details;LOG("[work256] callback_end session=%u thread=%llx target=%08x serial=%llu frame_depth=%u\n",session,(unsigned long long)work256_thread(c),address,(unsigned long long)serial,work256_frame_depth);}
    }pthread_mutex_unlock(&work256_lock);}
}
static void work256_event(Cpu*c){work256_callback(c,0x5daf88u);}
static void work256_repeat(Cpu*c){work256_callback(c,0xc29120u);}
static void work256_batch(Cpu*c){work256_callback(c,0xe78a7cu);}
static void work256_install(unsigned receiver_hooks){
    work256_hooks=0;
    work256_hooks|=!!fnhook_set_outer(0x5da8fcu,hle_register("work256.frame",work256_frame));
    work256_hooks|=(!!fnhook_set_outer(0xda67b4u,hle_register("work256.submit",work256_submit)))<<1;
    work256_hooks|=(!!fnhook_set_outer(0x5daf88u,hle_register("work256.events",work256_event)))<<2;
    work256_hooks|=(!!fnhook_set_outer(0xc29120u,hle_register("work256.recurring",work256_repeat)))<<3;
    work256_hooks|=(!!fnhook_set_outer(0xe78a7cu,hle_register("work256.batch",work256_batch)))<<4;
    // Existing trace hooks already observe these receivers, so do not replace them.
    if(receiver_hooks==7u)work256_hooks|=32;
    LOG("[work256] installed=%02x expected=3f; observer off until requested, no_pause\n",work256_hooks);
}
