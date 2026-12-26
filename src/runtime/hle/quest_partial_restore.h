// Xth opt-in offline partial checkpoint trial. Not quest admission or full rollback.
static atomic_int partial_request;
static FILE *partial_file;
static uint64_t partial_arm,partial_until,partial_follow_until,partial_next;
static uint32_t partial_en,partial_info,partial_q,partial_quest,partial_slot;
static unsigned partial_phase,partial_invalidated,partial_hook_ok,partial_samples,partial_pending_waits,partial_no_delta_waits;
typedef struct {uint32_t identity[22],hp;uint16_t flinch[8],sever[8];uint8_t count[16];} PartialState;
static PartialState partial_saved;
void quest_partial_restore_request(void){atomic_store(&partial_request,1);}
static void partial_restore_invalidate(uint32_t en){if(partial_phase&&partial_en==en)partial_invalidated=1;}
static void partial_end(const char *why){
    if(partial_file){fprintf(partial_file,"end reason=%s phase=%u samples=%u pending_waits=%u no_delta_waits=%u\n",why,partial_phase,partial_samples,partial_pending_waits,partial_no_delta_waits);fclose(partial_file);partial_file=NULL;}
    partial_phase=0;partial_en=0;LOG("[restore233] %s; export log\n",why);
}
static int partial_context(uint32_t *q,uint32_t *quest){
    *q=LD32(0x1a8ad90u);uint32_t gc=LD32(0x1a8ca48u);
    if(ldn_net_up()||!trace_pointer(*q,6000)||!trace_pointer(gc,80)||LD8(gc+76)!=255)return 0;
    uint32_t d=LD32(*q+164);if(!trace_pointer(d,12))return 0;*quest=LD32(d+8);return *quest!=0;
}
static int partial_read(uint32_t en,uint32_t q,PartialState *s){
    if(!trace_pointer(en,47676))return 1;
    uint32_t info=LD32(en+5160);if(!trace_pointer(info,24032))return 2;
    if((LD32(en+12)&7u)!=2||!LD8(en+46585)||LD8(en+30290)!=1||LD8(info+416)!=1||LD16(info+438)>=10000||!LD8(en+29728))return 3;
    uint32_t hp=LD32(info+880),base=LD32(info+884);
    if(!hp||hp>base||base>100000000u||!LD32(en+30196)||!LD32(en+29428))return 4;
    memset(s,0,sizeof *s);
    uint32_t sel=LD32(0x1a8ae38u);if(!trace_pointer(sel,0xd790))return 5;
    s->identity[0]=info;s->identity[1]=LD32(en);s->identity[2]=LD16(en+46576);s->identity[3]=LD16(info+438);
    s->identity[4]=LD8(info+23744);s->identity[5]=LD32(en+30196);s->identity[6]=LD32(en+30188);
    s->identity[7]=base;s->identity[8]=LD32(info+888);s->identity[9]=LD32(info+892);
    s->identity[10]=LD8(en+4180);s->identity[11]=LD8(en+29732);s->identity[12]=LD32(info+424);
    s->identity[13]=LD8(info+23742);s->identity[14]=LD32(sel+0xd750);s->identity[15]=LD32(q+5472);
    s->identity[16]=LD32(q+184);s->identity[17]=LD32(en+29428);
    // Persistent large-monster records, including remaining counts. No timers included.
    uint32_t hash=2166136261u;for(unsigned i=0;i<80;i++)hash=(hash^LD8(q+4820+i))*16777619u;
    s->identity[18]=hash;s->identity[19]=LD8(en+29728);
    uint64_t scale=hpscale_checkpoint_signature();s->identity[20]=(uint32_t)scale;s->identity[21]=(uint32_t)(scale>>32);s->hp=hp;
    for(unsigned i=0;i<8;i++){
        uint32_t a=info+956+12*i;s->count[2*i]=LD8(a);s->count[2*i+1]=LD8(a+1);
        s->flinch[i]=LD16(a+2);s->sever[i]=LD16(a+4);
        if(s->flinch[i]>4095||(s->sever[i]!=65535u&&s->sever[i]>32767u))return 6;
    }
    return 0;
}
static int partial_pending_clear(uint32_t info){
    if(LD8(info+1092)||LD16(info+940)||LD16(info+928)||LD16(info+1156)||LD8(info+1254)||LD8(info+1255))return 0;
    for(unsigned i=0;i<88;i++)if(LD8(info+1160+i))return 0;
    return LD32(info+1248)==0;
}
static unsigned partial_compatible(const PartialState*a,const PartialState*b){
    if(memcmp(a->identity,b->identity,sizeof a->identity))return 1;
    if(memcmp(a->count,b->count,sizeof a->count))return 2;
    if(!b->hp||b->hp>a->hp)return 3;
    for(unsigned i=0;i<8;i++)if((a->sever[i]==65535u)!=(b->sever[i]==65535u))return 4;
    return 0;
}
static unsigned partial_delta(const PartialState*a,const PartialState*b){
    unsigned n=a->hp!=b->hp;for(unsigned i=0;i<8;i++)n+=(a->flinch[i]!=b->flinch[i])+(a->sever[i]!=b->sever[i]);return n;
}
static void partial_line(const char *when,const PartialState*s){
    fprintf(partial_file,"%s t=%llu hp=%u parts=",when,(unsigned long long)plat_now_ns(),s->hp);
    for(unsigned i=0;i<8;i++)fprintf(partial_file,"%s%u:%u:%u:%u",i?",":"",s->count[2*i],s->count[2*i+1],s->flinch[i],s->sever[i]);
    fputc('\n',partial_file);
}
static void partial_tick(void){
    if(!partial_phase&&!atomic_load(&partial_request))return;
    uint64_t now=plat_now_ns();uint32_t q=0,quest=0;
    if(atomic_exchange(&partial_request,0)){
        if(partial_phase){partial_end("canceled");return;}
        partial_file=fopen("quest-partial-restore.txt","w");if(!partial_file)return;
        fputs("restore233 schema=1 offline one application; whitelist HP + eight flinch/sever durability pairs; not action/quest rollback\n",partial_file);
        if(!partial_hook_ok||!partial_context(&q,&quest)){partial_end("refused_context_or_hook");return;}
        partial_q=q;partial_quest=quest;partial_en=partial_info=0;partial_invalidated=partial_samples=partial_pending_waits=partial_no_delta_waits=0;
        partial_phase=1;partial_arm=now+5000000000ull;partial_until=now+25000000000ull;
        fputs("armed capture_after=5s deadline=25s\n",partial_file);fflush(partial_file);return;
    }
    if(!partial_context(&q,&quest)||q!=partial_q||quest!=partial_quest||partial_invalidated){partial_end("aborted_identity_context_or_reinit");return;}
    if(ferror(partial_file)){partial_end("file_error");return;}
    if(now>=partial_until){partial_end(partial_phase==2?"no_delta_or_pending_hits_timeout":"timeout");return;}
    if(partial_phase==1){
        if(now<partial_arm)return;
        uint32_t manager=LD32(0x1a51fe0u);if(!trace_pointer(manager,68)){partial_end("invalid_manager");return;}
        for(unsigned i=0;i<10;i++){
            uint32_t en=LD32(manager+28+4*i);PartialState s;
            if(partial_read(en,q,&s)||!partial_pending_clear(s.identity[0]))continue;
            partial_saved=s;partial_en=en;partial_info=s.identity[0];partial_slot=i;partial_phase=2;partial_arm=now+1000000000ull;
            fprintf(partial_file,"captured en=%08x info=%08x slot=%u quest=%u species=%u id=%u\n",en,partial_info,i,quest,s.identity[2],s.identity[3]);partial_line("capture",&s);
            fputs("identity22=",partial_file);for(unsigned k=0;k<22;k++)fprintf(partial_file,"%s%08x",k?",":"",s.identity[k]);fputc('\n',partial_file);fflush(partial_file);return;
        }
        if(now>=partial_arm+5000000000ull)partial_end("refused_no_eligible_living_monster");return;
    }
    uint32_t manager=LD32(0x1a51fe0u);
    if(!trace_pointer(manager,68)||LD32(manager+28+4*partial_slot)!=partial_en){partial_end("aborted_slot_changed");return;}
    PartialState current;int bad=partial_read(partial_en,q,&current);
    if(bad){fprintf(partial_file,"guard=%d\n",bad);partial_end("aborted_monster_not_eligible");return;}
    if(partial_phase==3){
        if(now>=partial_next){partial_next=now+100000000ull;partial_line("follow",&current);++partial_samples;fflush(partial_file);}
        if(now>=partial_follow_until)partial_end("applied_monitor_complete");return;
    }
    unsigned incompatible=partial_compatible(&partial_saved,&current);
    if(incompatible){for(unsigned k=0;k<22;k++)if(partial_saved.identity[k]!=current.identity[k])fprintf(partial_file,"identity_changed field=%u before=%08x after=%08x\n",k,partial_saved.identity[k],current.identity[k]);fprintf(partial_file,"guard=%u\n",incompatible);partial_end("aborted_baseline_count_or_visual_changed");return;}
    if(now<partial_arm)return;
    if(!partial_pending_clear(partial_info)){++partial_pending_waits;return;}
    if(!partial_delta(&partial_saved,&current)){++partial_no_delta_waits;return;}
    partial_line("before_apply",&current);
    if(fflush(partial_file)||ferror(partial_file)){partial_end("file_error_before_apply");return;}
    // Snapshot exact before image so every byte outside the whitelist is checked.
    unsigned char info_before[24032],object_before[47676],quest_before[6000];
    memcpy(quest_before,G2H(q),sizeof quest_before);
    memcpy(info_before,G2H(partial_info),sizeof info_before);memcpy(object_before,G2H(partial_en),sizeof object_before);
    ST32(partial_info+880,partial_saved.hp);
    for(unsigned i=0;i<8;i++){ST16(partial_info+958+12*i,partial_saved.flinch[i]);ST16(partial_info+960+12*i,partial_saved.sever[i]);}
    unsigned unexpected=0;
    for(unsigned i=0;i<sizeof info_before;i++){
        int allowed=i>=880&&i<884;
        for(unsigned k=0;k<8;k++)if(i>=958+12*k&&i<962+12*k)allowed=1;
        if(!allowed&&info_before[i]!=LD8(partial_info+i))++unexpected;
    }
    // info can be embedded within the object; mask only its exact whitelist bytes.
    for(unsigned i=0;i<sizeof object_before;i++){
        uint32_t address=partial_en+i;int allowed=address>=partial_info+880&&address<partial_info+884;
        for(unsigned k=0;k<8;k++)if(address>=partial_info+958+12*k&&address<partial_info+962+12*k)allowed=1;
        if(!allowed&&object_before[i]!=LD8(address))++unexpected;
    }
    for(unsigned i=0;i<sizeof quest_before;i++)if(quest_before[i]!=LD8(q+i))++unexpected;
    PartialState after;int read_error=partial_read(partial_en,q,&after);
    fprintf(partial_file,"applied_once fields_changed=%u unexpected_bytes=%u read_error=%d exact_values=%d\n",partial_delta(&partial_saved,&current),unexpected,read_error,!read_error&&!partial_delta(&partial_saved,&after));
    if(!read_error)partial_line("after_apply",&after);fflush(partial_file);
    partial_phase=3;
    if(unexpected||read_error||partial_delta(&partial_saved,&after)){partial_end("applied_verification_failed");return;}
    partial_follow_until=now+3000000000ull;partial_next=now;return;
}
static void partial_reset_hook(Cpu*c){fnhook_call_next(c,0x37260cu);partial_tick();portable_tick();}
static void partial_restore_install(void){partial_hook_ok=!!fnhook_set_outer(0x37260cu,hle_register("restore233.partial",partial_reset_hook));LOG("[restore233] reset_hook=%u default off\n",partial_hook_ok);}
