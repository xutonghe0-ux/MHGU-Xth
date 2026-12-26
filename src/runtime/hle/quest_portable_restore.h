// Xth offline cross-initialization numeric checkpoint experiment.
#include "quest_portable_codec.h"
static atomic_int portable_request;
static FILE *portable_log;
static uint64_t portable_session,portable_serial,portable_until,portable_arm,portable_follow,portable_next;
static struct {uint32_t en;uint64_t generation;} portable_objects[32];
static unsigned portable_phase,portable_samples,portable_slot,portable_rejected[8],portable_detail_count;
static unsigned portable_last_reason[10];
static uint32_t portable_en,portable_q,portable_quest,portable_source[PORT_WORDS];
static uint64_t portable_target_generation;
static unsigned portable_seed_mode,portable_seed_hook_ok,portable_seed_done;
static uint32_t portable_seed_en,portable_seed_attack;
static uint64_t portable_seed_generation;
void quest_portable_seed_request(void){atomic_store(&portable_request,3);}
void quest_portable_capture_request(void){atomic_store(&portable_request,1);}
void quest_portable_apply_request(void){atomic_store(&portable_request,2);}
// Allocation and initialization generations are distinct: nested script setup
// must not masquerade as allocation. Real later state init still revokes a seed.
static void portable_end(const char *why);
static unsigned portable_state_depth;
static uint32_t portable_initializing_en;
static uint32_t portable_creation_en;
static void portable_note_generation(uint32_t en){
    if(!trace_pointer(en,47676))return;
    if(LD16(en+46576)&0x1000u)return;
    unsigned i=0;while(i<32&&portable_objects[i].en&&portable_objects[i].en!=en)++i;
    if(i==32){i=0;for(unsigned k=1;k<32;k++)if(portable_objects[k].generation<portable_objects[i].generation)i=k;}
    portable_objects[i].en=en;portable_objects[i].generation=++portable_serial;
}
static void portable_initialization_event(uint32_t en,uint32_t address,int entering){
    if(address==0x2b8c54u){
        if(entering){
            if(!portable_state_depth){
                portable_initializing_en=en;
                if(portable_seed_mode&&portable_seed_done&&portable_seed_en==en&&portable_creation_en!=en)portable_end("aborted_later_state_initialization");
            }
            ++portable_state_depth;
        }else if(portable_state_depth){--portable_state_depth;if(!portable_state_depth)portable_initializing_en=0;}
    }else if(entering&&portable_seed_mode&&portable_seed_done&&portable_seed_en==en){
        if(address==0x270a5cu)portable_end("aborted_resource_replaced_after_seed");
        else if(address==0x2826b4u&&portable_creation_en!=en&&(!portable_state_depth||portable_initializing_en!=en))portable_end("aborted_script_reset_outside_initialization");
    }
}
static uint64_t portable_generation(uint32_t en){for(unsigned i=0;i<32;i++)if(portable_objects[i].en==en)return portable_objects[i].generation;return 0;}
static void portable_end(const char *why){
    if(portable_log){fprintf(portable_log,"end reason=%s phase=%u samples=%u rejected=%u,%u,%u,%u,%u,%u,%u,%u\n",why,portable_phase,portable_samples,portable_rejected[0],portable_rejected[1],portable_rejected[2],portable_rejected[3],portable_rejected[4],portable_rejected[5],portable_rejected[6],portable_rejected[7]);fclose(portable_log);portable_log=NULL;}
    portable_phase=0;portable_en=0;LOG("[restore234] %s; export log\n",why);
}
static void portable_pack_bytes(uint32_t*w,unsigned start,uint32_t address,unsigned n){
    for(unsigned i=0;i<n;i++)w[start+i/4]|=(uint32_t)LD8(address+i)<<(8*(i%4));
}
static int portable_describe(uint32_t en,uint32_t q,uint32_t quest,PartialState*s,uint32_t*w){
    int basic=partial_read(en,q,s);if(basic)return 100+basic;
    if(!partial_pending_clear(s->identity[0]))return 110;
    for(unsigned i=0;i<16;i++)if(s->count[i])return 200+i;
    if(s->identity[13])return 220;
    if(s->identity[4])return 221;
    uint32_t info=s->identity[0],dt=LD32(en+30188),manager=LD32(0x1a51fe0u);
    if(!trace_pointer(dt,108)||!trace_pointer(manager,9600))return 3;
    uint32_t defs=LD32(dt+104),nr=LD32(manager+9596);
    if(!trace_pointer(defs,80)||!trace_pointer(nr,108))return 3;
    uint32_t table=LD32(nr+100),count=LD32(nr+104);
    if(!count||count>65536u)return 3;
    memset(w,0,PORT_BYTES);w[0]=0x50435158u;w[1]=1;w[2]=PORT_BYTES;w[4]=0x6be3424cu;w[5]=0x3bfb26afu;
    uint64_t generation=portable_generation(en);if(!generation)return 4;
    w[6]=(uint32_t)portable_session;w[7]=(uint32_t)(portable_session>>32);w[8]=(uint32_t)generation;w[9]=(uint32_t)(generation>>32);
    uint32_t key[PORT_KEYS]={quest,s->identity[2],s->identity[3],s->identity[4],s->identity[7],s->identity[8],s->identity[9],s->identity[20],s->identity[21],LD8(info+924),LD8(info+925),LD8(info+926),s->identity[15],s->identity[14],LD32(dt+100)};
    memcpy(w+PORT_KEY,key,sizeof key);w[PORT_HP]=s->hp;
    for(unsigned i=0;i<8;i++){w[PORT_FLINCH+i]=s->flinch[i];w[PORT_SEVER+i]=s->sever[i];}
    portable_pack_bytes(w,PORT_PARTDEF,defs,80);
    for(unsigned i=0;i<3;i++){
        uint32_t row=key[9+i];if(row>=count||table>0xefffffffu-32*row||!trace_pointer(table+32*row,32))return 5;
        portable_pack_bytes(w,PORT_ROWS+8*i,table+32*row,32);
    }
    unsigned ended=0;for(unsigned i=0;i<64;i++){unsigned c=LD8(dt+8+i);if(!c){ended=1;break;}w[PORT_PATH+i/4]|=(uint32_t)c<<(8*(i%4));}
    if(!ended)return 6;
    if(key[5]!=0x3f800000u||key[6]!=key[4])return 7;
    return 0;
}
static int portable_save(const uint32_t*w){
    unsigned char bytes[PORT_BYTES];port_encode(w,bytes);
    FILE*f=fopen("quest-portable-checkpoint.tmp","wb");if(!f)return 0;
    int ok=fwrite(bytes,1,sizeof bytes,f)==sizeof bytes;if(fclose(f))ok=0;
    if(!ok){remove("quest-portable-checkpoint.tmp");return 0;}
    // Only this diagnostic's own prior checkpoint is replaced.
    remove("quest-portable-checkpoint.bin");
    if(rename("quest-portable-checkpoint.tmp","quest-portable-checkpoint.bin"))return 0;
    return 1;
}
static int portable_load(uint32_t*w){
    unsigned char b[PORT_BYTES];FILE*f=fopen("quest-portable-checkpoint.bin","rb");if(!f)return 20;
    unsigned n=(unsigned)fread(b,1,sizeof b,f);int extra=fgetc(f),bad=ferror(f);fclose(f);
    if(extra!=-1||bad)return 21;return port_decode(b,n,w);
}
void quest_portable_poll(void){
    int request=atomic_exchange(&portable_request,0);
    if(request){
        if(portable_phase){portable_end("canceled");return;}
        portable_log=fopen("quest-portable-restore.txt",request==1?"w":"a");if(!portable_log)return;
        fprintf(portable_log,"restore234 schema=1 pointer-free cross-generation numeric trial session=%llu request=%d\n",(unsigned long long)portable_session,request);
        uint32_t q=0,quest=0;int inquest=partial_context(&q,&quest);
        if(ldn_net_up()||partial_phase||atomic_load(&partial_request)||area_diag_create_hooks!=63||!partial_hook_ok||(request==3&&!portable_seed_hook_ok)){portable_end("refused_context_or_hooks");return;}
        portable_seed_mode=request==3;portable_seed_done=portable_seed_en=0;portable_seed_generation=0;
        portable_samples=portable_en=portable_detail_count=0;memset(portable_last_reason,0,sizeof portable_last_reason);memset(portable_rejected,0,sizeof portable_rejected);portable_until=plat_now_ns()+300000000000ull;
        if(request==1){
            if(!inquest){portable_end("capture_requires_offline_quest");return;}
            // Invalidate a prior test checkpoint so failed capture cannot silently reuse it.
            remove("quest-portable-checkpoint.bin");
            portable_q=q;portable_quest=quest;portable_phase=1;portable_arm=plat_now_ns()+5000000000ull;portable_until=portable_arm+5000000000ull;
            fputs("capture_armed delay=5s eligibility_window=5s requires_injured_and_no_part_count_changes\n",portable_log);
        }else{
            uint32_t gc=LD32(0x1a8ca48u);
            if(!trace_pointer(gc,80)||LD8(gc+76)>7){portable_end("apply_must_be_armed_in_town");return;}
            int error=portable_load(portable_source);if(error){fprintf(portable_log,"decode_error=%d\n",error);portable_end("checkpoint_missing_or_invalid");return;}
            portable_phase=2;portable_q=portable_quest=0;
            fprintf(portable_log,"apply_armed source_quest=%u source_hp=%u source_base=%u source_generation=%u:%u source_session=%u:%u\n",portable_source[PORT_KEY],portable_source[PORT_HP],portable_source[PORT_KEY+4],portable_source[9],portable_source[8],portable_source[7],portable_source[6]);
        }
        fflush(portable_log);
    }
    if(!portable_phase)return;
    if(ldn_net_up()||partial_phase||atomic_load(&partial_request)){portable_end("aborted_online_or_other_trial");return;}
    if(plat_now_ns()>=portable_until)portable_end(portable_phase==1?"capture_no_eligible_injured_pristine_monster":"deadline");
}
static int portable_commit(uint32_t en,uint32_t q,const PartialState*current,const uint32_t*w){
    uint32_t info=current->identity[0];unsigned char before_info[24032],before_object[47676],before_quest[6000];
    memcpy(before_info,G2H(info),sizeof before_info);memcpy(before_object,G2H(en),sizeof before_object);memcpy(before_quest,G2H(q),sizeof before_quest);
    ST32(info+880,w[PORT_HP]);for(unsigned i=0;i<8;i++){ST16(info+958+12*i,w[PORT_FLINCH+i]);ST16(info+960+12*i,w[PORT_SEVER+i]);}
    unsigned unexpected=0;
    for(unsigned i=0;i<sizeof before_info;i++){
        int allowed=i>=880&&i<884;for(unsigned k=0;k<8;k++)if(i>=958+12*k&&i<962+12*k)allowed=1;
        if(!allowed&&before_info[i]!=LD8(info+i))++unexpected;
    }
    for(unsigned i=0;i<sizeof before_object;i++){
        uint32_t a=en+i;int allowed=a>=info+880&&a<info+884;for(unsigned k=0;k<8;k++)if(a>=info+958+12*k&&a<info+962+12*k)allowed=1;
        if(!allowed&&before_object[i]!=LD8(a))++unexpected;
    }
    for(unsigned i=0;i<sizeof before_quest;i++)if(before_quest[i]!=LD8(q+i))++unexpected;
    PartialState after;int error=partial_read(en,q,&after),exact=!error&&after.hp==w[PORT_HP];
    if(!error)for(unsigned i=0;i<8;i++)if(after.flinch[i]!=w[PORT_FLINCH+i]||after.sever[i]!=w[PORT_SEVER+i])exact=0;
    fprintf(portable_log,"applied_once source_hp=%u before_hp=%u after_hp=%u exact=%d unexpected_bytes=%u read_error=%d\n",w[PORT_HP],current->hp,error?0:after.hp,exact,unexpected,error);
    fflush(portable_log);return exact&&!unexpected;
}
static void portable_tick(void){
    if(!portable_phase)return;
    uint64_t now=plat_now_ns();if(now>=portable_until){portable_end(portable_phase==1?"capture_no_eligible_injured_pristine_monster":"deadline");return;}
    if(ldn_net_up()||partial_phase||atomic_load(&partial_request)){portable_end("aborted_online_or_other_trial");return;}
    uint32_t q=0,quest=0;int valid=partial_context(&q,&quest);
    if(portable_phase==1&&(!valid||q!=portable_q||quest!=portable_quest)){portable_end("capture_quest_changed");return;}
    if(portable_phase==2&&!valid)return;
    if(portable_phase==2&&!portable_q){portable_q=q;portable_quest=quest;fprintf(portable_log,"destination_quest_bound id=%u q=%08x\n",quest,q);}
    if(portable_phase>=2&&(!valid||q!=portable_q||quest!=portable_quest)){portable_end("destination_quest_changed");return;}
    if(portable_phase==2&&quest!=portable_source[PORT_KEY]){portable_end("incompatible_quest");return;}
    if(ferror(portable_log)){portable_end("log_write_failed");return;}
    uint32_t manager=LD32(0x1a51fe0u);if(!trace_pointer(manager,9600))return;
    if(portable_phase==3){
        if(LD32(manager+28+4*portable_slot)!=portable_en||portable_generation(portable_en)!=portable_target_generation){portable_end("applied_then_generation_changed");return;}
        PartialState s;int error=partial_read(portable_en,q,&s);if(error){portable_end("applied_then_lifecycle_changed");return;}
        if(now>=portable_next){portable_next=now+100000000ull;++portable_samples;fprintf(portable_log,"follow t=%llu hp=%u parts=",(unsigned long long)now,s.hp);for(unsigned i=0;i<8;i++)fprintf(portable_log,"%s%u:%u:%u:%u",i?",":"",s.count[2*i],s.count[2*i+1],s.flinch[i],s.sever[i]);fputc('\n',portable_log);fflush(portable_log);}
        if(now>=portable_follow)portable_end("cross_generation_applied_monitor_complete");return;
    }
    if(portable_phase==1&&now<portable_arm)return;
    for(unsigned i=0;i<10;i++){
        uint32_t en=LD32(manager+28+4*i),w[PORT_WORDS];PartialState s;
        int describe_error=portable_describe(en,q,quest,&s,w);
        if(describe_error){
            unsigned bucket=describe_error>=200?2:describe_error>=100?1:(unsigned)describe_error;
            if(bucket<8)++portable_rejected[bucket];
            if(portable_detail_count<64&&portable_last_reason[i]!=(unsigned)describe_error&&trace_pointer(en,47676)){
                uint32_t info=LD32(en+5160);
                if(trace_pointer(info,24032)&&LD16(info+438)<10000){
                    portable_last_reason[i]=describe_error;++portable_detail_count;
                    fprintf(portable_log,"capture_reject slot=%u reason=%d en=%08x id=%u life=%u enabled=%u loaded=%u component=%u runs=%u hp=%u base=%u visual=%u appearance=%u pending_clear=%d counts=",i,describe_error,en,LD16(info+438),LD32(en+12)&7u,LD8(en+46585),LD8(en+30290),LD8(info+416),LD8(en+29728),LD32(info+880),LD32(info+884),LD8(info+23742),LD8(info+23744),partial_pending_clear(info));
                    for(unsigned k=0;k<8;k++)fprintf(portable_log,"%s%u:%u",k?",":"",LD8(info+956+12*k),LD8(info+957+12*k));
                    fputc('\n',portable_log);fflush(portable_log);
                }
            }
            continue;
        }
        if(portable_phase==1){
            if(!s.hp||s.hp>=s.identity[7]){++portable_rejected[0];continue;}
            unsigned char encoded[PORT_BYTES];uint32_t checked[PORT_WORDS];port_encode(w,encoded);int error=port_decode(encoded,sizeof encoded,checked);
            if(error){fprintf(portable_log,"capture_validation_error=%d\n",error);portable_end("capture_not_representable");return;}
            fprintf(portable_log,"captured quest=%u species=%u id=%u hp=%u base=%u generation=%llu en_local_only=%08x\n",quest,w[PORT_KEY+1],w[PORT_KEY+2],s.hp,s.identity[7],(unsigned long long)portable_generation(en),en);
            portable_end(portable_save(w)?"checkpoint_saved_no_guest_writes":"checkpoint_save_failed");return;
        }
        if(portable_seed_mode&&(!portable_seed_done||en!=portable_seed_en||portable_generation(en)!=portable_seed_generation))continue;
        if(portable_seed_mode&&LD8(s.identity[0]+925)!=portable_seed_attack){portable_end("seed_attack_row_changed");return;}
        if(w[PORT_KEY+1]!=portable_source[PORT_KEY+1]||w[PORT_KEY+2]!=portable_source[PORT_KEY+2])continue;
        if(w[6]==portable_source[6]&&w[7]==portable_source[7]&&w[8]==portable_source[8]&&w[9]==portable_source[9]){portable_end("refused_same_initialization_generation");return;}
        unsigned differences=0;
        for(unsigned k=PORT_KEY;k<107;k++){
            if(k>=PORT_HP&&k<PORT_PARTDEF)continue;
            if(portable_source[k]!=w[k]){++differences;fprintf(portable_log,"compat_difference word=%u source=%08x destination=%08x attack_row_only=%d\n",k,portable_source[k],w[k],k==PORT_KEY+10||(k>=PORT_ROWS+8&&k<PORT_ROWS+16));}
        }
        fprintf(portable_log,"compat_difference_count=%u; attack row remains destination-owned and is never written\n",differences);
        unsigned field=0;int mismatch=port_match(portable_source,w,&field);
        if(mismatch){fprintf(portable_log,"incompatible code=%d field_word=%u source=%08x destination=%08x\n",mismatch,field,portable_source[field],w[field]);portable_end("incompatible_baseline_or_resource");return;}
        if(portable_seed_mode)fprintf(portable_log,"native_baseline_verified hp=%u base=%u hp_row=%u part_row=%u attack_row=%u\n",s.hp,s.identity[7],w[19],w[21],LD8(s.identity[0]+925));
        if(s.hp!=s.identity[9]){portable_end("destination_already_damaged");return;}
        fprintf(portable_log,"destination_validated en_local_only=%08x generation=%llu base=%u checkpoint_hp=%u\n",en,(unsigned long long)portable_generation(en),s.identity[7],portable_source[PORT_HP]);
        if(fflush(portable_log)||ferror(portable_log)){portable_end("log_failed_before_commit");return;}
        if(!portable_commit(en,q,&s,portable_source)){portable_end("applied_verification_failed");return;}
        portable_en=en;portable_slot=i;portable_target_generation=portable_generation(en);portable_phase=3;portable_follow=now+3000000000ull;portable_next=now;return;
    }
}
// This hook only changes prospective selectors before native initialization. It never
// reruns init or forces a final HP value. Existing post-init guards still govern apply.
static void portable_seed_before(uint32_t en){
    if(!portable_seed_mode||portable_phase!=2||ldn_net_up()||portable_seed_done)return;
    if(portable_creation_en!=en){portable_end("seed_outside_first_creation");return;}
    uint32_t q=0,quest=0;
    if(!partial_context(&q,&quest)||quest!=portable_source[PORT_KEY]||!trace_pointer(en,47676))return;
    uint32_t info=LD32(en+5160);
    if(!trace_pointer(info,24032)||LD16(en+46576)!=portable_source[PORT_KEY+1]||LD16(info+438)!=portable_source[PORT_KEY+2])return;
    if((LD32(en+12)&7u)!=2||LD8(en+30290)!=1||LD8(info+416)!=0||(int32_t)LD32(info+880)!=-1){portable_end("seed_refused_already_initialized");return;}
    uint64_t generation=portable_generation(en);
    if(!generation){portable_end("seed_missing_generation");return;}
    if((uint32_t)portable_session==portable_source[6]&&(uint32_t)(portable_session>>32)==portable_source[7]&&(uint32_t)generation==portable_source[8]&&(uint32_t)(generation>>32)==portable_source[9]){portable_end("seed_same_generation");return;}
    uint32_t dt=LD32(en+30188),manager=LD32(0x1a51fe0u);
    if(!trace_pointer(dt,108)||!trace_pointer(manager,9600)){portable_end("seed_resources_unavailable");return;}
    uint32_t defs=LD32(dt+104),nr=LD32(manager+9596);
    if(!trace_pointer(defs,80)||!trace_pointer(nr,108)||LD32(dt+100)!=portable_source[24]){portable_end("seed_dtbase_mismatch");return;}
    for(unsigned i=0;i<80;i++)if(LD8(defs+i)!=((portable_source[PORT_PARTDEF+i/4]>>(8*(i%4)))&255u)){portable_end("seed_part_definition_mismatch");return;}
    unsigned ended=0;
    for(unsigned i=0;i<64;i++){
        unsigned c=LD8(dt+8+i),expected=(portable_source[PORT_PATH+i/4]>>(8*(i%4)))&255u;
        if(c!=expected){portable_end("seed_resource_name_mismatch");return;}if(!c){ended=1;break;}
    }
    if(!ended){portable_end("seed_resource_name_invalid");return;}
    uint32_t count=LD32(nr+104),table=LD32(nr+100);
    if(!count||count>65536){portable_end("seed_table_invalid");return;}
    for(unsigned col=0;col<3;col+=2){
        unsigned row=portable_source[19+col];
        if(row>=count||table>0xefffffffu-32*row||!trace_pointer(table+32*row,32)){portable_end("seed_row_out_of_range");return;}
        for(unsigned k=0;k<32;k++)if(LD8(table+32*row+k)!=((portable_source[PORT_ROWS+8*col+k/4]>>(8*(k%4)))&255u)){portable_end("seed_row_definition_mismatch");return;}
    }
    uint64_t scale=hpscale_checkpoint_signature();
    if((uint32_t)scale!=portable_source[17]||(uint32_t)(scale>>32)!=portable_source[18]){portable_end("seed_effective_scale_mismatch");return;}
    uint32_t old_hp=LD8(info+924),old_part=LD8(info+926);portable_seed_attack=LD8(info+925);
    fprintf(portable_log,"preinit_seed_planned en=%08x generation=%llu hp_row=%u>%u part_row=%u>%u attack_row_preserved=%u\n",en,(unsigned long long)generation,old_hp,portable_source[19],old_part,portable_source[21],portable_seed_attack);
    if(fflush(portable_log)||ferror(portable_log)){portable_end("seed_log_failed");return;}
    ST8(info+924,portable_source[19]);ST8(info+926,portable_source[21]);
    portable_seed_done=1;portable_seed_en=en;portable_seed_generation=generation;
    fprintf(portable_log,"preinit_seeded hp_row=%u part_row=%u attack_row=%u; final HP not written, native initialization follows\n",LD8(info+924),LD8(info+926),LD8(info+925));fflush(portable_log);
}
static void portable_baseline_hook(Cpu*c){portable_seed_before(c->r[0]);fnhook_call_next(c,0x2a4c4cu);}
// Scope the two ordinary baseline/script passes to the native first-creation call.
// Later state resets and resource replacement remain outside this permission.
static void portable_creation_hook(Cpu*c){
    uint32_t previous=portable_creation_en,en=c->r[0];
    if(portable_phase&&portable_seed_done&&portable_seed_en==en)portable_end("aborted_repeated_first_creation");
    portable_creation_en=en;
    fnhook_call_next(c,0x2ad59cu);
    portable_creation_en=previous;
}
static void portable_install(void){portable_session=plat_now_ns();if(!portable_session)portable_session=1;unsigned baseline=!!fnhook_set_outer(0x2a4c4cu,hle_register("restore237.preinit",portable_baseline_hook));unsigned creation=!!fnhook_set_outer(0x2ad59cu,hle_register("restore239.creation",portable_creation_hook));portable_seed_hook_ok=baseline&&creation;}
