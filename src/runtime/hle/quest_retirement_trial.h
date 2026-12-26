// Xth offline single-object retirement trial. No loading, admission or save writes.
static atomic_int retire_request,retire_on;
static pthread_mutex_t retire_lock=PTHREAD_MUTEX_INITIALIZER;
static FILE *retire_file;
static unsigned retire_phase,retire_hooks,retire_events,retire_overflow,retire_called;
static unsigned retire_destructor_started,retire_destructor_done,retire_unlinked,retire_reused;
static uint32_t retire_target,retire_q,retire_quest,retire_script,retire_dt;
static uint64_t retire_arm,retire_deadline;
static unsigned retire_reject_last[10],retire_reject_counts[16],retire_details;
static _Thread_local unsigned retire_destructor_scope;
void quest_retirement_request(void){atomic_store(&retire_request,1);}
static void retire_end(const char *reason){
    if(retire_file){fputs("rejection_counts",retire_file);for(unsigned i=1;i<14;i++)fprintf(retire_file," %u:%u",i,retire_reject_counts[i]);fputc('\n',retire_file);}
    if(retire_file){fprintf(retire_file,"end reason=%s calls=%u destructor_started=%u destructor_returned=%u update_unlinked=%u reused=%u events=%u overflow=%u\n",reason,retire_called,retire_destructor_started,retire_destructor_done,retire_unlinked,retire_reused,retire_events,retire_overflow);fclose(retire_file);retire_file=NULL;}
    retire_phase=0;atomic_store(&retire_on,0);LOG("[retire240] %s; export log\n",reason);
}
static void retire_event(const char *name,uint32_t arg){
    if(retire_events++<128){fprintf(retire_file,"event t=%llu name=%s target=%08x arg=%08x\n",(unsigned long long)plat_now_ns(),name,retire_target,arg);fflush(retire_file);}
    else retire_overflow=1;
}
static int retire_conflict(void){return partial_phase||portable_phase||atomic_load(&partial_request)||atomic_load(&portable_request)||atomic_load(&area_diag_on)||motion_probe_file||motion_probe_armed_at;}
// Keep the native shared-resource branch intact; this first test is restricted
// to a sole instance of the selected species and well-formed owned resources.
static int retire_shared_safe(uint32_t manager,uint32_t en){
    uint16_t species=LD16(en+46576);
    for(unsigned i=0;i<10;i++){
        uint32_t other=LD32(manager+28+4*i);if(!other||other==en)continue;
        if(!trace_pointer(other,47676)||LD16(other+46576)==species)return 0;
    }
    for(unsigned i=0;i<6;i++){
        uint32_t a=manager+9548+8*i,res=LD32(a);
        if(LD8(a+5)&&LD16(a+6)==species&&res){
            if(!trace_pointer(res,96)||!LD32(res+72)||!(LD32(res+80)&1u)||(LD32(res+80)&0x50u))return 0;
        }
    }
    return 1;
}
void quest_retirement_poll(void){
    int request=atomic_exchange(&retire_request,0);
    if(!request&&!atomic_load(&retire_on))return;
    pthread_mutex_lock(&retire_lock);
    if(request){
        if(retire_phase){retire_end("user_cancel_no_more_calls");pthread_mutex_unlock(&retire_lock);return;}
        retire_file=fopen("quest-retirement-trial.txt","w");
        if(!retire_file){pthread_mutex_unlock(&retire_lock);return;}
        retire_events=retire_overflow=retire_called=retire_destructor_started=retire_destructor_done=retire_unlinked=retire_reused=0;
        retire_target=retire_script=retire_dt=0;
        memset(retire_reject_last,0,sizeof retire_reject_last);memset(retire_reject_counts,0,sizeof retire_reject_counts);retire_details=0;
        fputs("retire240 offline single native removal; quest10125 species47 only; target leaves quest; no save writes; not a B loading test\n",retire_file);
        if(retire_hooks!=15||!area_diag_core_hooks||ldn_net_up()||retire_conflict()||!partial_context(&retire_q,&retire_quest)||retire_quest!=10125||!dispatch_lookup(0x25d4fcu))retire_end("refused_context_hooks_or_other_trial");
        else{retire_phase=1;retire_arm=plat_now_ns()+5000000000ull;retire_deadline=retire_arm+10000000000ull;atomic_store(&retire_on,1);fputs("armed delay=5s eligible_window=10s; close settings, do not attack\n",retire_file);fflush(retire_file);}
    }
    if(retire_phase){
        uint32_t q=0,id=0;
        if(!partial_context(&q,&id)||q!=retire_q||id!=retire_quest)retire_end("context_changed_observation_stopped");
        else if(retire_conflict())retire_end("other_trial_started_observation_stopped");
        else if(ferror(retire_file))retire_end("log_error");
        else if(retire_phase==2&&retire_reused&&!retire_destructor_done)retire_end("allocation_reused_without_destructor_confirmation");
        else if(retire_phase==2&&retire_destructor_done)retire_end(retire_overflow?"destructor_returned_but_event_overflow":"native_removal_and_destructor_returned");
        else if(plat_now_ns()>=retire_deadline)retire_end(retire_phase==1?"no_eligible_target":"destructor_not_confirmed_before_timeout");
    }
    pthread_mutex_unlock(&retire_lock);
}
static void retire_tick(Cpu *c){
    if(!atomic_load(&retire_on))return;
    quest_retirement_poll();
    pthread_mutex_lock(&retire_lock);
    if(retire_phase!=1||plat_now_ns()<retire_arm){pthread_mutex_unlock(&retire_lock);return;}
    uint32_t manager=LD32(0x1a51fe0u),q=0,id=0,en=0,slot=0;PartialState state;
    if(!partial_context(&q,&id)||q!=retire_q||id!=retire_quest||!trace_pointer(manager,10804)||retire_conflict()){retire_end("boundary_context_changed");pthread_mutex_unlock(&retire_lock);return;}
    unsigned count=LD32(manager+68);
    if(!count||count>10){retire_end("invalid_manager_count");pthread_mutex_unlock(&retire_lock);return;}
    for(slot=0;slot<10;slot++){
        en=LD32(manager+28+4*slot);
        unsigned reason=0,read_error=0,broken=0;uint32_t info=0;
        if(!en)reason=1;
        else if(!trace_pointer(en,47676))reason=2;
        else if(LD32(en)!=0x19cc110u)reason=3;
        else if(LD16(en+46576)!=47)reason=4;
        else if((read_error=partial_read(en,q,&state)))reason=5;
        else{
            info=state.identity[0];for(unsigned k=0;k<16;k++)broken|=state.count[k];
            if(LD32(en+12)&0x2000u)reason=6;
            else if(LD8(info+437)!=slot)reason=7;
            else if((state.identity[12]&9)==9&&!retire_shared_safe(manager,en))reason=8;
            else if(state.identity[4])reason=9;
            else if(state.identity[13])reason=10;
            else if(!partial_pending_clear(info))reason=11;
            else if(broken)reason=12;
            else if(LD32(0x19cc110u+4)!=0x10aeaf0u||LD32(0x19cc110u+64)!=0x2c9eb4u||LD32(0x19cc110u+544)!=0x26bf40u)reason=13;
        }
        if(reason){
            ++retire_reject_counts[reason];unsigned key=reason|(read_error<<8);
            if(retire_reject_last[slot]!=key&&retire_details<64){
                retire_reject_last[slot]=key;++retire_details;
                fprintf(retire_file,"candidate_rejected slot=%u reason=%u partial_read_error=%u ptr=%08x manager_count=%u\n",slot,reason,read_error,en,count);
                if(trace_pointer(en,47676)){
                    info=LD32(en+5160);
                    fprintf(retire_file,"candidate_object vt=%08x species=%u flags=%08x enabled=%u loaded=%u runs=%u\n",LD32(en),LD16(en+46576),LD32(en+12),LD8(en+46585),LD8(en+30290),LD8(en+29728));
                    if(trace_pointer(info,24032))fprintf(retire_file,"candidate_info slot=%u component=%u hp=%u base=%u flags424=%08x appearance=%u visual=%u pending_clear=%d\n",LD8(info+437),LD8(info+416),LD32(info+880),LD32(info+884),LD32(info+424),LD8(info+23744),LD8(info+23742),partial_pending_clear(info));
                    fprintf(retire_file,"expected_vtable_entries actual=%08x,%08x,%08x expected=010aeaf0,002c9eb4,0026bf40\n",LD32(0x19cc110u+4),LD32(0x19cc110u+64),LD32(0x19cc110u+544));
                }
                fflush(retire_file);
            }
            continue;
        }
        break;
    }
    if(slot==10){pthread_mutex_unlock(&retire_lock);return;}
    retire_target=en;retire_script=state.identity[5];retire_dt=state.identity[6];retire_phase=2;retire_called=1;retire_deadline=plat_now_ns()+15000000000ull;
    fprintf(retire_file,"shared_branch=%u native_flags_preserved=%08x sole_species_instance_required=1\n",(state.identity[12]&9)==9,state.identity[12]);
    for(unsigned i=0;i<6;i++){uint32_t a=manager+9548+8*i;fprintf(retire_file,"manager_resource slot=%u ptr=%08x owned=%u species=%u\n",i,LD32(a),LD8(a+5),LD16(a+6));}
    fprintf(retire_file,"selected target=%08x allocation_generation=%llu slot=%u species=47 hp=%u base=%u count=%u script=%08x dtbase=%08x; calling native remove once\n",en,(unsigned long long)portable_generation(en),slot,state.hp,state.identity[7],count,retire_script,retire_dt);
    if(fflush(retire_file)||ferror(retire_file)){retire_called=0;retire_end("log_failed_before_call");pthread_mutex_unlock(&retire_lock);return;}
    pthread_mutex_unlock(&retire_lock);
    Cpu saved=*c;c->r[0]=manager;c->r[1]=en;guest_call(c,0x25d4fcu);*c=saved;
    // The original call can retire or destroy its subject: never dereference en again.
    pthread_mutex_lock(&retire_lock);
    if(retire_phase==2){
        int removed=trace_pointer(manager,72)&&LD32(manager+28+4*slot)==0&&LD32(manager+68)==count-1;
        fprintf(retire_file,"native_return slot_cleared_and_count_decremented=%d; no target dereference\n",removed);fflush(retire_file);
        if(!removed)retire_end("native_slot_removal_not_confirmed");
    }
    pthread_mutex_unlock(&retire_lock);
}
static void retire_destructor_hook(Cpu *c){
    uint32_t en=c->r[0];int tracked=0;
    if(atomic_load(&retire_on)){pthread_mutex_lock(&retire_lock);if(retire_phase==2&&en==retire_target){tracked=1;retire_destructor_started++;retire_event("destructor_enter",en);}pthread_mutex_unlock(&retire_lock);}
    if(tracked)++retire_destructor_scope;
    fnhook_call_next(c,0x10aeaf0u);
    if(tracked){--retire_destructor_scope;pthread_mutex_lock(&retire_lock);if(retire_phase==2&&retire_target==en){retire_destructor_done++;retire_event("destructor_return_no_object_read",en);}pthread_mutex_unlock(&retire_lock);}
}
static void retire_unlink_hook(Cpu *c){
    if(atomic_load(&retire_on)){pthread_mutex_lock(&retire_lock);if(retire_phase==2&&c->r[1]==retire_target){retire_unlinked++;retire_event("update_list_unlink_enter",c->r[1]);}pthread_mutex_unlock(&retire_lock);}
    fnhook_call_next(c,0xe077a8u);
}
static void retire_release_hook(Cpu *c){
    if(retire_destructor_scope&&atomic_load(&retire_on)){pthread_mutex_lock(&retire_lock);if(retire_phase==2&&(c->r[0]==retire_script||c->r[0]==retire_dt))retire_event(c->r[0]==retire_script?"script_release_inside_destructor":"dtbase_release_inside_destructor",c->r[0]);pthread_mutex_unlock(&retire_lock);}
    fnhook_call_next(c,0xa87660u);
}
static void retire_factory_hook(Cpu *c){
    fnhook_call_next(c,0x24ebccu);
    if(atomic_load(&retire_on)){pthread_mutex_lock(&retire_lock);if(retire_phase==2&&c->r[0]==retire_target){retire_reused=1;retire_event("allocation_address_reused",c->r[0]);}pthread_mutex_unlock(&retire_lock);}
}
static void retire_install(void){
    retire_hooks=!!fnhook_set_outer(0x10aeaf0u,hle_register("retire240.destructor",retire_destructor_hook));
    retire_hooks|=(!!fnhook_set_outer(0xe077a8u,hle_register("retire240.unlink",retire_unlink_hook)))<<1;
    retire_hooks|=(!!fnhook_set_outer(0xa87660u,hle_register("retire240.release",retire_release_hook)))<<2;
    retire_hooks|=(!!fnhook_set_outer(0x24ebccu,hle_register("retire240.factory",retire_factory_hook)))<<3;
}
