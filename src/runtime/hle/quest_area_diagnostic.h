// Xth-owned, opt-in read-only lifecycle recorder. No guest calls or writes.
// Included by quest_flow_trace.c after trace_pointer(). Addresses: main v1.4.0.
static atomic_int area_diag_request,area_diag_on;
static unsigned area_diag_waiting,area_diag_create_hooks;
static uint32_t area_diag_seen[10][5],area_diag_first_update[10];
static pthread_mutex_t area_diag_lock=PTHREAD_MUTEX_INITIALIZER;
static FILE *area_diag_file;
static uint64_t area_diag_until,area_diag_next;
static uint32_t area_diag_quest,area_diag_qobject;
static unsigned area_diag_seq,area_diag_snapshots,area_diag_events,area_diag_hooks,area_diag_core_hooks;
static uint32_t area_diag_consumers[128];
static unsigned area_diag_consumer_count,area_diag_consumer_overflow;
void quest_creation_diagnostic_request(void){atomic_store(&area_diag_request,2);}
void quest_area_diagnostic_request(void){atomic_store(&area_diag_request,1);}
static uint32_t area_diag_current_quest(uint32_t *object){
    uint32_t q=LD32(0x1a8ad90u),gc=LD32(0x1a8ca48u);*object=q;
    if(!trace_pointer(q,6000)||!trace_pointer(gc,80)||LD8(gc+76)!=255)return 0;
    uint32_t d=LD32(q+164);return trace_pointer(d,12)?LD32(d+8):0;
}
static void area_diag_end(const char *why){
    if(area_diag_file){fprintf(area_diag_file,"end reason=%s snapshots=%u events=%u consumers=%u consumer_capacity_exceeded=%u\n",why,area_diag_snapshots,area_diag_events,area_diag_consumer_count,area_diag_consumer_overflow);fclose(area_diag_file);area_diag_file=NULL;}
    atomic_store(&area_diag_on,0);LOG("[area231] finished reason=%s; export log\n",why);
}
static int area_diag_ready(void){
    if(!area_diag_file)return 0;
    uint32_t q=0,id=area_diag_current_quest(&q);
    if(area_diag_waiting&&id){area_diag_waiting=0;area_diag_quest=id;area_diag_qobject=q;fprintf(area_diag_file,"quest_bound id=%u qptr=%08x t=%llu\n",id,q,(unsigned long long)plat_now_ns());}
    if(ldn_net_up()||(!area_diag_waiting&&(id!=area_diag_quest||q!=area_diag_qobject))){area_diag_end("quest_changed_or_online");return 0;}
    if(plat_now_ns()>=area_diag_until){area_diag_end("time_limit");return 0;}
    if(ferror(area_diag_file)||ftell(area_diag_file)>=16*1024*1024){area_diag_end("file_limit_or_error");return 0;}
    return 1;
}
static void area_diag_bytes(const char *label,uint32_t address,unsigned bytes){
    fprintf(area_diag_file,"raw label=%s ptr=%08x bytes=%u valid=%d data=",label,address,bytes,trace_pointer(address,bytes));
    if(trace_pointer(address,bytes))for(unsigned i=0;i<bytes;i++)fprintf(area_diag_file,"%02x",LD8(address+i));
    fputc('\n',area_diag_file);
}
static void area_diag_enemy(const char *phase,uint32_t en){
    if(!trace_pointer(en,47676)){fprintf(area_diag_file,"enemy phase=%s ptr=%08x invalid=1\n",phase,en);return;}
    uint32_t info=LD32(en+5160),vt=LD32(en);
    if(!trace_pointer(info,24032)||LD16(info+438)>=10000)return;
    // Vtables reside in main's image, outside trace_pointer()'s heap range.
    unsigned main_vt=vt>=0x1900000u&&vt<0x1a00000u;
    fprintf(area_diag_file,"enemy phase=%s ptr=%08x info=%08x species=%u id=%u area=%u life=%u enabled=%u loaded=%u component=%u appearance=%u persistent_visual=%02x hp=%d hp884=%d hp892=%d action=%08x vt=%08x cleanup=%08x retire=%08x\n",
      phase,en,info,LD16(en+46576),LD16(info+438),LD8(en+4180),LD32(en+12)&7,LD8(en+46585),LD8(en+30290),LD8(info+416),LD8(info+23744),LD8(info+23742),(int32_t)LD32(info+880),(int32_t)LD32(info+884),(int32_t)LD32(info+892),LD32(en+29664),vt,main_vt?LD32(vt+544):0,main_vt?LD32(vt+64):0);
    fprintf(area_diag_file,"retention flags424=%08x script_table=%08x script_resource=%08x\n",LD32(info+424),LD32(en+29428),LD32(en+30196));
    area_diag_bytes("parts_8x12",info+956,96);
    area_diag_bytes("persistent_23732",info+23732,52);
    area_diag_bytes("persistent_24016",info+24016,16);
    area_diag_bytes("script_current_and_group_stack",en+29424,100);
    area_diag_bytes("script_normal_stack_and_returns",en+29520,124);
    area_diag_bytes("inline_script",en+47668,8);
    uint32_t res=LD32(en+30196);
    fprintf(area_diag_file,"script_resource ptr=%08x valid=%d pc=%08x normal_depth=%u group_depth=%u\n",res,trace_pointer(res,192),LD32(en+29432),LD8(en+29516),LD8(en+29447));
    if(trace_pointer(res,192)){area_diag_bytes("resource_name",res+8,64);area_diag_bytes("resource_metadata",res+100,16);}
    unsigned layers=LD32(en+1188);
    fprintf(area_diag_file,"layers count=%u valid=%d\n",layers,layers<=8);
    if(layers<=8)for(unsigned k=0;k<layers;k++){
        uint32_t a=en+320*k;
        fprintf(area_diag_file,"layer k=%u motion=%04x frame=%08x prev=%08x speed=%08x flags=%08x blend=%08x\n",k,LD16(a+1204),LD32(a+1276),LD32(a+1280),LD32(a+1292),LD32(a+1212),LD32(a+1296));
        area_diag_bytes("event_current_previous_4x2",a+1472,32);
    }
}
static void area_diag_snapshot(const char *phase,uint32_t subject){
    fprintf(area_diag_file,"snapshot seq=%u t=%llu phase=%s subject=%08x quest=%u qptr=%08x\n",++area_diag_seq,(unsigned long long)plat_now_ns(),phase,subject,area_diag_quest,area_diag_qobject);
    ++area_diag_snapshots;
    uint32_t q=area_diag_qobject,manager=LD32(0x1a51fe0u);
    if(trace_pointer(q,6000))area_diag_bytes("quest_large_records_pointer_local_only",q+4820,80);
    if(trace_pointer(q,6000))area_diag_bytes("quest_phase_bank",q+5324,24);
    if(trace_pointer(manager,9624)){
        fprintf(area_diag_file,"manager ptr=%08x count=%u spawn_paused=%u\n",manager,LD32(manager+68),LD8(manager+9620));
        for(unsigned i=0;i<64;i++){
            uint32_t d=manager+4624+76*i;
            if(LD8(d+8)){fprintf(area_diag_file,"descriptor slot=%u\n",i);area_diag_bytes("description_76",d,76);}
        }
        if(subject)area_diag_enemy(phase,subject);
        else for(unsigned i=0;i<10;i++){uint32_t en=LD32(manager+28+4*i);if(en)area_diag_enemy(phase,en);}
    }else fputs("manager invalid=1\n",area_diag_file);
    for(unsigned i=0;i<area_diag_consumer_count;i++){
        uint32_t node=area_diag_consumers[i];
        if(!trace_pointer(node,128))continue;
        uint32_t en=LD32(node+108),state=LD32(node+124);
        fprintf(area_diag_file,"consumer_observation node=%08x owner=%08x state=%08x association_unverified=1\n",node,en,state);
        // Addresses can be reused: retain the owner and configuration for offline matching.
        area_diag_bytes("event_consumer_header",node,128);
        if(trace_pointer(state,36))area_diag_bytes("event_consumer_cursor",state,36);
    }
    if(fflush(area_diag_file)||ferror(area_diag_file))area_diag_end("write_error");
}
static void area_diag_mark(const char *phase,uint32_t subject){
    if(!atomic_load(&area_diag_on))return;
    pthread_mutex_lock(&area_diag_lock);
    if(area_diag_ready()){
        if(area_diag_events++<500)area_diag_snapshot(phase,subject);
        else area_diag_end("event_limit");
    }
    pthread_mutex_unlock(&area_diag_lock);
}
static void area_diag_tick(void){
    if(!atomic_load(&area_diag_on)&&!atomic_load(&area_diag_request))return;
    pthread_mutex_lock(&area_diag_lock);
    int request=atomic_exchange(&area_diag_request,0);
    if(request){
        if(area_diag_file)area_diag_end("manual_stop");
        else{
            area_diag_seq=area_diag_snapshots=area_diag_events=area_diag_consumer_count=area_diag_consumer_overflow=0;
            uint32_t q=0,id=area_diag_current_quest(&q);
            area_diag_file=fopen("quest-area-lifecycle.txt","w");
            if(area_diag_file){
                fprintf(area_diag_file,"area232 schema=2 read-only offline-only duration=300s period=1s hooks=%02x core_hooks=%02x create_hooks=%02x; raw pointers LOCAL ONLY; matching identity and retention requires offline analysis; no automatic success verdict\n",area_diag_hooks,area_diag_core_hooks,area_diag_create_hooks);
                if(area_diag_hooks!=15||area_diag_core_hooks!=3||(request==2&&area_diag_create_hooks!=63))area_diag_end("refused_missing_hooks");
                else if((!id&&request!=2)||ldn_net_up())area_diag_end("refused_not_offline_quest");
                else{area_diag_waiting=request==2;memset(area_diag_seen,0,sizeof area_diag_seen);memset(area_diag_first_update,0,sizeof area_diag_first_update);if(area_diag_waiting){id=0;q=0;}area_diag_quest=id;area_diag_qobject=q;area_diag_seq=area_diag_snapshots=area_diag_events=area_diag_consumer_count=area_diag_consumer_overflow=0;memset(area_diag_consumers,0,sizeof area_diag_consumers);area_diag_until=plat_now_ns()+300000000000ull;area_diag_next=0;atomic_store(&area_diag_on,1);LOG("[area231] recording normal area unload/recreate for five minutes; press again to stop\n");}
            }else LOG("[area231] cannot open log\n");
        }
    }
    if(area_diag_ready()&&!area_diag_waiting){
        uint32_t manager=LD32(0x1a51fe0u);
        if(trace_pointer(manager,68))for(unsigned i=0;i<10;i++){
            uint32_t en=LD32(manager+28+4*i);if(!trace_pointer(en,47676))continue;
            uint32_t info=LD32(en+5160);if(!trace_pointer(info,24032)||LD16(info+438)>=10000)continue;
            uint32_t v[5]={en,LD8(en+46585)|(LD8(en+30290)<<8)|(LD8(info+416)<<16),LD32(en+29428),LD32(en+30196),LD16(info+438)};
            unsigned changed=0;for(unsigned k=0;k<5;k++)if(v[k]!=area_diag_seen[i][k])changed=1;
            if(changed&&area_diag_events<500){memcpy(area_diag_seen[i],v,sizeof v);++area_diag_events;area_diag_snapshot("readiness_transition",en);if(!area_diag_file)break;}
        }
    }
    if(area_diag_ready()&&plat_now_ns()>=area_diag_next){area_diag_next=plat_now_ns()+1000000000ull;area_diag_snapshot("manager_return",0);}
    pthread_mutex_unlock(&area_diag_lock);
}
static void area_diag_store(Cpu *c){
    uint32_t en=c->r[1];area_diag_mark("store_before",en);
    fnhook_call_next(c,0x25ed44u);area_diag_mark("store_after",en);
}
static void area_diag_unload(Cpu *c){
    area_diag_mark("unload_before",0);fnhook_call_next(c,0x260560u);area_diag_mark("unload_after",0);
}
static void area_diag_remove(Cpu *c){
    uint32_t en=c->r[1];partial_restore_invalidate(en);portable_note_generation(en);area_diag_mark("remove_before",en);
    fnhook_call_next(c,0x25d4fcu); // Never dereference the retired subject afterward.
    area_diag_mark("remove_after",0);
}
static void area_diag_consumer(Cpu *c){
    if(atomic_load(&area_diag_on)){
        pthread_mutex_lock(&area_diag_lock);
        uint32_t node=c->r[0];
        if(area_diag_ready()&&trace_pointer(node,128)){
            uint32_t en=LD32(node+108),state=LD32(node+124);
            if(trace_pointer(en,47676)){
                uint32_t info=LD32(en+5160);
                if(trace_pointer(info,440)&&LD16(info+438)<10000){
                    unsigned i=0;while(i<area_diag_consumer_count&&area_diag_consumers[i]!=node)++i;
                    if(i==128&&!area_diag_consumer_overflow++){fputs("consumer_capacity_exceeded=1; consumer coverage incomplete\n",area_diag_file);}
                    if(i==area_diag_consumer_count&&i<128){area_diag_consumers[area_diag_consumer_count++]=node;fprintf(area_diag_file,"consumer_discovered node=%08x owner=%08x id=%u state=%08x\n",node,en,LD16(info+438),state);area_diag_bytes("event_consumer_header",node,128);if(trace_pointer(state,36))area_diag_bytes("event_consumer_cursor",state,36);fflush(area_diag_file);}
                }
            }
        }
        pthread_mutex_unlock(&area_diag_lock);
    }
    fnhook_call_next(c,0xd1f33cu);
}
static void area_diag_creation_call(Cpu *c,uint32_t address,const char *before,const char *after,int result_subject){
    uint32_t en=c->r[0];if(!result_subject){partial_restore_invalidate(en);portable_initialization_event(en,address,1);}area_diag_mark(before,result_subject?0:en);
    fnhook_call_next(c,address);if(result_subject)portable_note_generation(c->r[0]);else portable_initialization_event(en,address,0);area_diag_mark(after,result_subject?c->r[0]:en);
}
static void area_diag_factory(Cpu*c){area_diag_creation_call(c,0x24ebccu,"factory_before","factory_after",1);}
static void area_diag_loader(Cpu*c){
    if(!atomic_load(&area_diag_on)){fnhook_call_next(c,0x27051cu);return;}
    uint32_t en=c->r[0];unsigned before=trace_pointer(en,30292)?LD8(en+30290):255;
    fnhook_call_next(c,0x27051cu);
    if(trace_pointer(en,30292)&&LD8(en+30290)!=before)area_diag_mark("loader_readiness_changed",en);
}
static void area_diag_resource(Cpu*c){area_diag_creation_call(c,0x270a5cu,"script_resource_before","script_resource_after",0);}
static void area_diag_script(Cpu*c){area_diag_creation_call(c,0x2826b4u,"script_init_before","script_init_after",0);}
static void area_diag_init(Cpu*c){area_diag_creation_call(c,0x2b8c54u,"state_init_before","state_init_after",0);}
static void area_diag_update(Cpu*c){
    uint32_t en=c->r[0];int record=0;
    if(atomic_load(&area_diag_on)&&trace_pointer(en,47676)){
        uint32_t info=LD32(en+5160);
        if(trace_pointer(info,440)&&LD16(info+438)<10000){
            unsigned i=0;while(i<10&&area_diag_first_update[i]&&area_diag_first_update[i]!=en)++i;
            if(i<10&&!area_diag_first_update[i]){area_diag_first_update[i]=en;record=1;}
        }
    }
    if(record)area_diag_mark("first_body_update_before",en);
    fnhook_call_next(c,0x2adb3cu);
    if(record)area_diag_mark("first_body_update_after",en);
}
static void area_diag_install(void){
    area_diag_create_hooks=0;
    area_diag_create_hooks|=!!fnhook_set_outer(0x24ebccu,hle_register("area232.factory",area_diag_factory));
    area_diag_create_hooks|=(!!fnhook_set_outer(0x27051cu,hle_register("area232.loader",area_diag_loader)))<<1;
    area_diag_create_hooks|=(!!fnhook_set_outer(0x270a5cu,hle_register("area232.resource",area_diag_resource)))<<2;
    area_diag_create_hooks|=(!!fnhook_set_outer(0x2826b4u,hle_register("area232.script",area_diag_script)))<<3;
    area_diag_create_hooks|=(!!fnhook_set_outer(0x2b8c54u,hle_register("area232.init",area_diag_init)))<<4;
    area_diag_create_hooks|=(!!fnhook_set_outer(0x2adb3cu,hle_register("area232.first_update",area_diag_update)))<<5;
    area_diag_hooks=0;
    area_diag_hooks|=!!fnhook_set_outer(0x25ed44u,hle_register("area231.store",area_diag_store));
    area_diag_hooks|=(!!fnhook_set_outer(0x260560u,hle_register("area231.unload",area_diag_unload)))<<1;
    area_diag_hooks|=(!!fnhook_set_outer(0x25d4fcu,hle_register("area231.remove",area_diag_remove)))<<2;
    area_diag_hooks|=(!!fnhook_set_outer(0xd1f33cu,hle_register("area231.event",area_diag_consumer)))<<3;
    LOG("[area231] hooks=%02x; recorder off until requested\n",area_diag_hooks);
}
