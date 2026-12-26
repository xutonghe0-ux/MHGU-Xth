// Opt-in offline synthetic absent-target trial; no live quest snapshot or admission.
static atomic_int absent_request;
static FILE *absent_file;
static unsigned absent_phase,absent_hook_ok,absent_scope,absent_skips,absent_samples;
static uint32_t absent_boot,absent_q,absent_def,absent_id;
static uint64_t absent_until,absent_observe_until,absent_next;
void quest_absent_target_request(void){atomic_store(&absent_request,1);}
static int absent_conflict(void){return clock_phase||resource_trial_phase||atomic_load(&retire_on)||retire_conflict();}
static void absent_end(const char*why){
    if(absent_file){fprintf(absent_file,"end reason=%s phase=%u skipped_initial_creations=%u samples=%u; synthetic local task only, no full rollback or admission\n",why,absent_phase,absent_skips,absent_samples);fclose(absent_file);absent_file=NULL;}
    absent_phase=absent_scope=0;LOG("[absent249] %s; export log\n",why);
}
static int absent_manager_empty(uint32_t manager){
    if(!trace_pointer(manager,9600)||LD32(manager+68))return 0;
    for(unsigned i=0;i<10;i++)if(LD32(manager+28+4*i))return 0;
    // Native lookup also checks 64 pending descriptors, not just live slots.
    for(unsigned i=0;i<64;i++)if(LD8(manager+4624+76*i+8))return 0;
    return 1;
}
// Pending descriptors also represent ordinary small monsters; match target identity.
static int absent_target_clear(uint32_t m){
    if(!trace_pointer(m,9600))return 0;
    unsigned live=0,pending=0,match=0,invalid=0;
    for(unsigned i=0;i<10;i++){
        uint32_t en=LD32(m+28+4*i);if(!en)continue;live++;
        if(!trace_pointer(en,47676)){invalid++;continue;}
        uint32_t info=LD32(en+5160);if(!trace_pointer(info,440)){invalid++;continue;}
        unsigned id=LD16(info+438),species=LD16(en+46576);
        int target=id==absent_id||species==47;if(target)match++;
        if(absent_samples==1||target)fprintf(absent_file,"live slot=%u id=%u species=%u target_match=%d\n",i,id,species,target);
    }
    for(unsigned i=0;i<64;i++){
        uint32_t a=m+4624+76*i;if(!LD8(a+8))continue;pending++;
        unsigned id=LD16(a+6),species=LD16(a+4);
        int target=id==absent_id||species==47;if(target)match++;
        if(absent_samples==1||target)fprintf(absent_file,"pending slot=%u id=%u species=%u target_match=%d state=%u\n",i,id,species,target,LD8(a+11));
    }
    fprintf(absent_file,"target_scan live=%u pending=%u target_matches=%u unreadable=%u manager_count=%u\n",live,pending,match,invalid,LD32(m+68));
    return !match&&!invalid;
}
void quest_absent_poll(void){
    if(atomic_exchange(&absent_request,0)){
        if(absent_phase){absent_end("user_cancel_no_further_writes");return;}
        absent_file=fopen("quest-absent-trial.txt","w");if(!absent_file)return;
        absent_skips=absent_samples=0;absent_boot=absent_q=0;
        fputs("absent249 quest=10125 species=47 offline-only synthetic depleted initial target; skip one first creation; no death event, objective completion or save write\n",absent_file);
        uint32_t gc=LD32(0x1a8ca48u);
        if(!absent_hook_ok||ldn_net_up()||absent_conflict()||!trace_pointer(gc,80)||LD8(gc+76)>7){absent_end("refused_context_or_hooks");return;}
        absent_phase=1;absent_until=plat_now_ns()+300000000000ull;
        fputs("armed next normal quest10125 departure within 5 minutes; after observation abandon task normally\n",absent_file);fflush(absent_file);
    }
    if(!absent_phase)return;
    if(ldn_net_up()||absent_conflict()){absent_end("online_or_other_trial_no_further_writes");return;}
    uint64_t now=plat_now_ns();if(now>=absent_until){absent_end("deadline_no_further_writes");return;}
    if(absent_phase!=3)return;
    uint32_t q=LD32(0x1a8ad90u),gc=LD32(0x1a8ca48u),m=LD32(0x1a51fe0u);
    if(q!=absent_q||!trace_pointer(q,6000)||!trace_pointer(gc,80)||LD8(gc+76)!=255||LD32(q+224)!=10125){absent_end("scene_changed");return;}
    if(now<absent_next)return;absent_next=now+100000000ull;++absent_samples;
    int empty=absent_target_clear(m),record=LD32(q+4820)==absent_id&&LD16(q+4824)==47&&!LD8(q+4826)&&LD32(q+4828)==absent_def;
    fprintf(absent_file,"follow sample=%u target_absent_live_and_pending=%d depleted_record_intact=%d task_mode=%u task_end=%u spawn_phase=%u extra_phase=%u permit=%u timer=%u\n",absent_samples,empty,record,LD8(q+80),LD8(q+85),LD8(q+72),LD8(q+5470),LD8(q+5474),LD32(q+28));fflush(absent_file);
    if(!empty||!record){absent_end("target_or_record_changed_no_further_writes");return;}
    if(LD8(q+80)!=2||LD8(q+85)){absent_end("task_state_changed_no_further_writes");return;}
    if(now>=absent_observe_until)absent_end("synthetic_absent_target_stayed_absent_10s");
}
static void absent_before_boot(uint32_t boot){
    absent_scope=0;
    if(!absent_phase||!trace_pointer(boot,204))return;
    if(ldn_net_up()||absent_conflict()){absent_end("boot_context_conflict");return;}
    if(!absent_boot)absent_boot=boot;
    if(absent_boot!=boot){absent_end("boot_object_changed");return;}
    if(absent_phase==1&&LD32(boot+200)==12)absent_scope=1;
}
static void absent_after_boot(uint32_t boot,uint32_t result){
    absent_scope=0;if(!absent_phase||boot!=absent_boot||result!=1)return;
    if(absent_phase!=2){absent_end("loaded_without_eligible_suppression");return;}
    absent_phase=3;absent_next=0;absent_observe_until=plat_now_ns()+10000000000ull;absent_until=absent_observe_until+5000000000ull;
    fputs("native_boot_completed observe=10s; skip ended, ordinary native updates continue\n",absent_file);fflush(absent_file);
}
static void absent_initial_hook(Cpu*c){
    if(absent_phase!=1||!absent_scope){fnhook_call_next(c,0x5a9f84u);return;}
    uint32_t q=c->r[0],def=c->r[1],m=LD32(0x1a51fe0u),data;
    int allowed=!ldn_net_up()&&!absent_conflict()&&q==LD32(0x1a8ad90u)&&trace_pointer(q,6000)&&def==q+4900&&c->r[2]==0&&c->r[3]==0&&c->r[14]==0x5add14u&&trace_pointer(c->r[13],4)&&!LD32(c->r[13]);
    if(allowed){data=LD32(q+164);allowed=trace_pointer(data,272)&&LD32(data+8)==10125&&LD32(q+224)==10125&&!(LD32(q+184)&8u)&&LD16(def)==47&&LD8(def+2)==1&&absent_manager_empty(m)&&dispatch_lookup(0x5aa104u);}
    if(allowed)for(unsigned i=1;i<5;i++)if(LD16(q+4900+36*i))allowed=0;
    if(!allowed){absent_end("initial_call_ineligible_original_continues");fnhook_call_next(c,0x5a9f84u);return;}
    fputs("commit_planned quest10125 sole_definition47 remaining1 caller5add14 boot_stage12 empty_live_and_pending; build local record id0 count0 without entity creation\n",absent_file);
    if(fflush(absent_file)||ferror(absent_file)){absent_end("log_failed_before_commit");fnhook_call_next(c,0x5a9f84u);return;}
    unsigned char before[6000];memcpy(before,G2H(q),sizeof before);
    // Same local builder as the original initial-creation function. Caller ignores r0.
    resource_trial_call(c,0x5aa104u,q,def,0,0);ST8(q+4826,0);
    unsigned unexpected=0;
    for(unsigned i=0;i<6000;i++)if(!(i>=4820&&i<4836)&&!(i>=5344&&i<5352)&&before[i]!=LD8(q+i))unexpected++;
    int exact=LD32(q+4820)==0&&LD16(q+4824)==47&&!LD8(q+4826)&&LD32(q+4828)==def&&!LD32(q+4832);
    absent_q=q;absent_def=def;absent_id=0;absent_skips=1;absent_phase=2;absent_scope=0;
    fprintf(absent_file,"committed_once exact=%d unexpected_task_bytes=%u initial_factory_skipped=1; no original monster factory or death event called\n",exact,unexpected);fflush(absent_file);
    if(!exact||unexpected)absent_end("commit_verification_failed_abandon_task_normally");
    c->r[0]=0; // Continue audited caller after the skipped initial factory.
}
static void absent_install(void){absent_hook_ok=!!fnhook_set_outer(0x5a9f84u,hle_register("absent249.initial",absent_initial_hook));}
