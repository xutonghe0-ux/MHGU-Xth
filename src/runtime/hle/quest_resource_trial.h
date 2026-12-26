#include "../quest_config_signature.h"
// Local town-only resource preparation. Never binds sQuest or starts a scene.
static atomic_int resource_trial_request,resource_compare_cancelled,resource_compare_delay_seconds;
static unsigned resource_compare_active_delay;
static atomic_int resource_compare_window_status;
unsigned quest_resource_compare_window_status(void){return (unsigned)atomic_load(&resource_compare_window_status);}
void quest_resource_compare_delay(unsigned seconds){atomic_store(&resource_compare_delay_seconds,seconds==8?8:0);}
static FILE *resource_trial_file;
static pthread_mutex_t resource_compare_mutex=PTHREAD_MUTEX_INITIALIZER;
static uint32_t resource_compare_pending[5],resource_compare_expected[5];
void quest_resource_compare_request(uint32_t request,uint32_t checksum,uint32_t signature,uint32_t minutes,uint32_t rate_bits){
    pthread_mutex_lock(&resource_compare_mutex);
    resource_compare_pending[0]=request;resource_compare_pending[1]=checksum;resource_compare_pending[2]=signature;resource_compare_pending[3]=minutes;resource_compare_pending[4]=rate_bits;
    atomic_store(&resource_compare_cancelled,0);atomic_store(&resource_trial_request,4);
    pthread_mutex_unlock(&resource_compare_mutex);
}

void quest_resource_compare_cancel(void){atomic_store(&resource_compare_cancelled,1);}
static uint32_t resource_trial_path,resource_trial_arc,resource_trial_q,resource_trial_gc,resource_trial_manager;
static uint32_t resource_trial_before[21];
static unsigned resource_trial_phase,resource_trial_released;
static unsigned resource_trial_shadow_mode;
static uint32_t resource_trial_shadow;
// Unbind also reads offset 7056; cover its complete audited access range.
#define RESOURCE_SHADOW_BYTES 7168u
#define RESOURCE_SHADOW_GUARD 64u
static uint64_t resource_trial_until,resource_trial_hold;
void quest_resource_trial_request(void){atomic_store(&resource_trial_request,1);}
void quest_resource_binding_request(void){atomic_store(&resource_trial_request,2);}
void quest_progress_binding_request(void){atomic_store(&resource_trial_request,3);}
static uint32_t resource_trial_call(Cpu*c,uint32_t fn,uint32_t a,uint32_t b,uint32_t d,uint32_t e){Cpu saved=*c;c->r[0]=a;c->r[1]=b;c->r[2]=d;c->r[3]=e;guest_call(c,fn);uint32_t result=c->r[0];*c=saved;return result;}
static int resource_trial_state(uint32_t out[21]){
    uint32_t q=LD32(0x1a8ad90u),gc=LD32(0x1a8ca48u),m=LD32(0x1a51fe0u);
    if(!trace_pointer(q,6000)||!trace_pointer(gc,80)||!trace_pointer(m,72)||LD8(gc+76)>7)return 0;
    out[0]=q;out[1]=gc;out[2]=m;
    unsigned offsets[]={160,164,168,172,176,184,224};
    for(unsigned i=0;i<7;i++)out[3+i]=LD32(q+offsets[i]);
    out[10]=LD32(m+68);for(unsigned i=0;i<10;i++)out[11+i]=LD32(m+28+4*i);
    return 1;
}
static void resource_trial_finish(Cpu*c,const char*reason){
    if(resource_trial_shadow_mode==4)atomic_store(&resource_compare_window_status,0);
    if(resource_trial_arc){uint32_t owned=resource_trial_arc;resource_trial_arc=0;resource_trial_call(c,0xa87660u,owned,0,0,0);resource_trial_released++;}
    if(resource_trial_file){uint32_t after[21];int valid=resource_trial_state(after),same=valid&&!memcmp(after,resource_trial_before,sizeof after);if(resource_trial_shadow_mode==4)LOG("[suite253] config_end req=%u base_checksum=%08x reason=%s release_calls=%u comparable=%d town_unchanged=%d\n",resource_compare_expected[0],resource_compare_expected[1],reason,resource_trial_released,valid,same);fprintf(resource_trial_file,"end reason=%s release_calls=%u protected_town_fields_comparable=%d protected_town_fields_unchanged=%d; excludes timers, caches and global heap; no pointer read after release\n",reason,resource_trial_released,valid,same);fclose(resource_trial_file);resource_trial_file=NULL;}
    resource_trial_phase=0;LOG("[resource243] %s; export log\n",reason);
}
// Private-record experiment: invoke definition/row builders only, never spawn.
static int resource_progress_rebind(Cpu*c){
    uint32_t q=resource_trial_shadow;
    if(!dispatch_lookup(0x5aadccu)||!dispatch_lookup(0x5aa104u))return 0;
    // Definition initialization has no nested calls or singleton lookups in audited body.
    resource_trial_call(c,0x5aadccu,q,0,0,0);
    uint32_t portable[5][3]={{0}};unsigned rows=0;
    for(unsigned i=0;i<5;i++){
        uint32_t def=q+4900+36*i,row=q+4820+16*i;
        unsigned species=LD16(def),count=LD8(def+5);
        if(!species)continue;
        if(species>=0x1000u||!count){fprintf(resource_trial_file,"progress_definition_rejected index=%u species=%u count=%u\n",i,species,count);return 0;}
        resource_trial_call(c,0x5aa104u,q,def,i,100+i);
        fprintf(resource_trial_file,"progress_first_build row=%u definition_species=%u definition_remaining=%u definition_available=%u native_id=%u native_species=%u native_remaining=%u pointer_matches=%d native_state=%u\n",i,species,LD8(def+2),count,LD32(row),LD16(row+4),LD8(row+6),LD32(row+8)==def,LD32(row+12));
        if(LD32(row)!=100+i||LD16(row+4)!=species||LD32(row+8)!=def||LD8(row+6)!=LD8(def+2)||LD32(row+12))return 0;
        // Synthetic depletion tests the scalar path only; no monster is killed.
        unsigned remaining=LD8(row+6);if(!remaining)return 0;remaining--;
        portable[i][0]=100+i;portable[i][1]=species;portable[i][2]=remaining;
        rows++;
    }
    if(!rows)return 0;
    // Reconstruct in a DIFFERENT private definition region. Never serialize pointers.
    const uint32_t destination=q+6008;
    memcpy(G2H(destination),G2H(q+4900),5*36);
    int exact=1;
    for(unsigned i=0;i<5;i++){
        if(!portable[i][1])continue;
        uint32_t row=q+4820+16*i,def=destination+36*i,old_def=q+4900+36*i;
        memset(G2H(row),0,16);
        resource_trial_call(c,0x5aa104u,q,def,i,portable[i][0]);
        if(LD16(row+4)!=portable[i][1]||portable[i][2]>LD8(row+6))exact=0;
        if(exact)ST8(row+6,portable[i][2]);
        int match=LD32(row)==portable[i][0]&&LD16(row+4)==portable[i][1]&&LD8(row+6)==portable[i][2]&&LD32(row+8)==def&&LD32(row+8)!=old_def&&!LD32(row+12);
        fprintf(resource_trial_file,"progress_rebind row=%u id=%u species=%u synthetic_remaining=%u local_pointer_rebound=%d exact=%d\n",i,portable[i][0],portable[i][1],portable[i][2],LD32(row+8)==def&&def!=old_def,match);
        if(!match)exact=0;
    }
    fprintf(resource_trial_file,"progress_rebind_summary rows=%u exact=%d; synthetic scalar checkpoint only; no spawn, kill event or real quest replacement\n",rows,exact);
    return exact;
}
void quest_resource_trial_poll(Cpu*c){
    pthread_mutex_lock(&resource_compare_mutex);
    int request=atomic_exchange(&resource_trial_request,0);
    if(atomic_exchange(&resource_compare_cancelled,0)){
        if(request==4)request=0;
        if(resource_trial_phase&&resource_trial_shadow_mode==4){pthread_mutex_unlock(&resource_compare_mutex);resource_trial_finish(c,"sidecar_cancelled_own_reference_released");return;}
    }
    if(request==4&&resource_trial_phase){
        // Retain latest queued comparison; do not overwrite the active request identity.
        atomic_store(&resource_trial_request,4);request=0;
    }else if(request==4)memcpy(resource_compare_expected,resource_compare_pending,sizeof resource_compare_expected);
    pthread_mutex_unlock(&resource_compare_mutex);
    if(!request&&!resource_trial_phase)return;
    if(request&&resource_trial_phase){resource_trial_finish(c,"user_cancel");return;}
    if(request){
        resource_trial_file=fopen("quest-resource-trial.txt",request==4?"a":"w");if(!resource_trial_file)return;
        resource_trial_released=0;resource_trial_arc=0;
        resource_trial_shadow_mode=request>=2?request:0;
        resource_compare_active_delay=request==4?(unsigned)atomic_load(&resource_compare_delay_seconds):0;
        if(request==4&&resource_compare_active_delay)atomic_store(&resource_compare_window_status,1);
        if(request==4)fprintf(resource_trial_file,"compare_begin request=%u base_checksum=%08x\n",resource_compare_expected[0],resource_compare_expected[1]);
        fprintf(resource_trial_file,"resource254 quest=10125 town-only mode=%s; no real quest bind, Start, spawn, or admission\n",resource_trial_shadow_mode==4?"online_local_config_compare":resource_trial_shadow_mode==3?"scratch_progress_rebind":resource_trial_shadow_mode?"scratch_bind_unbind":"prepare_release");
        if((resource_trial_shadow_mode==4?!ldn_net_up():ldn_net_up())||atomic_load(&retire_on)||retire_conflict()||!resource_trial_state(resource_trial_before)){resource_trial_finish(c,"refused_context_or_other_trial");return;}
        resource_trial_q=resource_trial_before[0];resource_trial_gc=resource_trial_before[1];resource_trial_manager=LD32(0x2326a64u);
        if(!trace_pointer(resource_trial_manager,181336)||!resource_trial_path){resource_trial_finish(c,"resource_manager_unavailable");return;}
        uint32_t vt=LD32(resource_trial_manager);if(vt<0x1900000u||vt>0x1a00000u||!dispatch_lookup(LD32(vt+48))||!dispatch_lookup(0xa87660u)){resource_trial_finish(c,"resource_functions_unavailable");return;}
        memcpy(G2H(resource_trial_path),"loc\\arc\\quest\\q0010125",23);
        if(fflush(resource_trial_file)||ferror(resource_trial_file)){resource_trial_finish(c,"log_failed_before_request");return;}
        resource_trial_phase=1;resource_trial_until=plat_now_ns()+15000000000ull;
        resource_trial_arc=resource_trial_call(c,LD32(vt+48),resource_trial_manager,0x2324df0u,resource_trial_path,2);
        fprintf(resource_trial_file,"requested arc=%08x mode=2 own_reference=1\n",resource_trial_arc);fflush(resource_trial_file);
        if(!resource_trial_arc){resource_trial_finish(c,"request_returned_null");return;}
    }
    uint32_t state[21];
    if((resource_trial_shadow_mode==4?!ldn_net_up():ldn_net_up())||atomic_load(&retire_on)||retire_conflict()||!resource_trial_state(state)||memcmp(state,resource_trial_before,sizeof state)||LD32(0x2326a64u)!=resource_trial_manager){resource_trial_finish(c,"context_changed_or_other_trial");return;}
    if(ferror(resource_trial_file)){resource_trial_finish(c,"log_error");return;}
    if(plat_now_ns()>=resource_trial_until){resource_trial_finish(c,"load_timeout_own_reference_released");return;}
    if(resource_trial_phase==2){if(plat_now_ns()>=resource_trial_hold)resource_trial_finish(c,"prepared_and_own_reference_released");return;}
    uint32_t arc=resource_trial_arc;
    if(!trace_pointer(arc,112)){resource_trial_finish(c,"invalid_archive_pointer");return;}
    uint32_t flags=LD32(arc+80);
    if(flags&0x50u){resource_trial_finish(c,"archive_failed_or_cancelled");return;}
    if(!(flags&1u))return;
    unsigned count=LD32(arc+104);uint32_t list=LD32(arc+100);
    if(count!=18||!trace_pointer(list,count*4)){resource_trial_finish(c,"archive_schema_not_expected_18_entries");return;}
    uint32_t data_res=LD32(list+4*(count-1)),link_res=LD32(list+4*(count-9));
    if(!trace_pointer(data_res,112)||!trace_pointer(link_res,112)||!(LD32(data_res+80)&1)||!(LD32(link_res+80)&1)||(LD32(data_res+80)&0x50)||(LD32(link_res+80)&0x50)||!LD32(data_res+100)||!LD32(link_res+100)){resource_trial_finish(c,"contained_resources_not_ready");return;}
    uint32_t data=LD32(data_res+108),link=LD32(link_res+108);
    if(!trace_pointer(data,272)||!trace_pointer(link,64)||LD32(data+8)!=10125){resource_trial_finish(c,"quest_data_identity_mismatch");return;}
    if(resource_trial_shadow_mode==4){
        if(resource_compare_active_delay){
            if(resource_trial_phase!=3){
                atomic_store(&resource_compare_window_status,2);resource_trial_phase=3;resource_trial_hold=plat_now_ns()+resource_compare_active_delay*1000000000ull;
                fprintf(resource_trial_file,"active_reference_window request=%u seconds=%u arc_owned=1 resources_ready=1; deliberately hold controller reference, no task initialization\n",resource_compare_expected[0],resource_compare_active_delay);
                LOG("[window254] held_reference req=%u seconds=%u own_arc_ref=1; cancel/disconnect can now be tested\n",resource_compare_expected[0],resource_compare_active_delay);fflush(resource_trial_file);
            }
            if(plat_now_ns()<resource_trial_hold)return;
        }
        uint32_t timing=LD32(0x2326764u);
        if(!trace_pointer(timing,108)){resource_trial_finish(c,"compare_clock_unavailable");return;}
        uint32_t signature=quest_config_scalar_signature(data),minutes=LD8(data+18),rate=LD32(timing+56);
        int match=signature==resource_compare_expected[2]&&minutes==resource_compare_expected[3]&&rate==resource_compare_expected[4];
        fprintf(resource_trial_file,"config_compare request=%u base_checksum=%08x source_signature=%08x local_signature=%08x source_minutes=%u local_minutes=%u source_rate_bits=%08x local_rate_bits=%08x compatible=%d; local resources only, no real quest bind or admission\n",resource_compare_expected[0],resource_compare_expected[1],resource_compare_expected[2],signature,resource_compare_expected[3],minutes,resource_compare_expected[4],rate,match);
        LOG("[join252] local_config_compare req=%u base_checksum=%08x compatible=%d source_signature=%08x local_signature=%08x; NO APPLY NO LOADING\n",resource_compare_expected[0],resource_compare_expected[1],match,resource_compare_expected[2],signature);
        resource_trial_finish(c,match?"online_local_config_compatible":"online_local_config_incompatible");return;
    }
    if(resource_trial_shadow_mode){
        // Validate all linked records that native binding dereferences before any call.
        for(unsigned i=0;i<5;i++){uint32_t res=LD32(link+4+4*i);if(res&&(!trace_pointer(res,112)||!(LD32(res+80)&1)||(LD32(res+80)&0x50)||!LD32(res+100)||!trace_pointer(LD32(res+108),28))){resource_trial_finish(c,"linked_spawn_record_unavailable");return;}}
        for(unsigned i=0;i<3;i++){uint32_t res=LD32(link+24+4*i);if(res&&!trace_pointer(res,168)){resource_trial_finish(c,"linked_description_unavailable");return;}}
        if(!resource_trial_shadow||!dispatch_lookup(0x5ade34u)||!dispatch_lookup(0x59e0e0u)||!dispatch_lookup(0xa87648u)){resource_trial_finish(c,"shadow_functions_unavailable");return;}
        memset(G2H(resource_trial_shadow),0,RESOURCE_SHADOW_BYTES);
        unsigned data_refs=LD32(data_res+72),link_refs=LD32(link_res+72);
        memset(G2H(resource_trial_shadow+RESOURCE_SHADOW_BYTES),0xa5,RESOURCE_SHADOW_GUARD);
        fprintf(resource_trial_file,"shadow_bind_begin scratch=%08x capacity=%u data_refs=%u link_refs=%u; next acquire extra ARC ref and transfer it\n",resource_trial_shadow,RESOURCE_SHADOW_BYTES,data_refs,link_refs);
        if(fflush(resource_trial_file)||ferror(resource_trial_file)){resource_trial_finish(c,"log_failed_before_binding");return;}
        // Keep our archive ref so contained resources remain valid through checking.
        resource_trial_call(c,0xa87648u,arc,0,0,0);
        resource_trial_call(c,0x5ade34u,resource_trial_shadow,arc,data_res,link_res);
        int bound=LD32(resource_trial_shadow+160)==data_res&&LD32(resource_trial_shadow+164)==data&&LD32(resource_trial_shadow+168)==link_res&&LD32(resource_trial_shadow+172)==link&&LD32(resource_trial_shadow+176)==arc&&LD32(resource_trial_shadow+224)==10125;
        fprintf(resource_trial_file,"shadow_bound fields_match=%d data_refs=%u link_refs=%u\n",bound,LD32(data_res+72),LD32(link_res+72));
        int progress=1;if(resource_trial_shadow_mode==3)progress=bound&&resource_progress_rebind(c);
        resource_trial_call(c,0x59e0e0u,resource_trial_shadow,0,0,0);
        int cleared=!LD32(resource_trial_shadow+160)&&!LD32(resource_trial_shadow+164)&&!LD32(resource_trial_shadow+168)&&!LD32(resource_trial_shadow+172)&&!LD32(resource_trial_shadow+176);
        int refs=LD32(data_res+72)==data_refs&&LD32(link_res+72)==link_refs;
        int guard=1;for(unsigned i=0;i<RESOURCE_SHADOW_GUARD;i++)if(LD8(resource_trial_shadow+RESOURCE_SHADOW_BYTES+i)!=0xa5)guard=0;
        fprintf(resource_trial_file,"shadow_unbound fields_cleared=%d data_link_refs_restored=%d guard_intact=%d residual_task_id=%u; scratch not installed as singleton\n",cleared,refs,guard,LD32(resource_trial_shadow+224));
        memset(G2H(resource_trial_shadow),0,RESOURCE_SHADOW_BYTES);
        resource_trial_finish(c,bound&&cleared&&refs&&guard&&progress?(resource_trial_shadow_mode==3?"shadow_progress_rebind_verified":"shadow_binding_unbinding_verified"):"shadow_binding_verification_failed");return;
    }
    fprintf(resource_trial_file,"prepared entries=%u quest=%u data_resource=%08x link_resource=%08x; local pointers only; hold=2s then release\n",count,LD32(data+8),data_res,link_res);fflush(resource_trial_file);
    resource_trial_phase=2;resource_trial_hold=plat_now_ns()+2000000000ull;
}
static void resource_trial_install(void){resource_trial_path=hle_alloc(64);resource_trial_shadow=hle_alloc(RESOURCE_SHADOW_BYTES+RESOURCE_SHADOW_GUARD);}
