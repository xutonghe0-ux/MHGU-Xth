// Opt-in offline cross-initialization quest clock experiment, not late admission.
#define CLOCK_WORDS 16u
#define CLOCK_BYTES 64u
static atomic_int clock_request;
static FILE *clock_log;
static uint32_t clock_source[CLOCK_WORDS],clock_q,clock_boot,clock_ready_q,clock_last,clock_initial;
static unsigned clock_phase,clock_samples,clock_decreased;
static uint64_t clock_until,clock_arm,clock_next;
void quest_clock_capture_request(void){atomic_store(&clock_request,1);}
void quest_clock_apply_request(void){atomic_store(&clock_request,2);}
// Hash only serialized scalar fields; skip vtable, padding, resource pointers
// (236..263) and serialized text handle (264..267).
static uint32_t clock_hash(uint32_t a,unsigned n){
    (void)n;static const unsigned char padding[]={33,39,47,89,109,123,137,151,165,179,191,197,203,209,229,230,231};
    uint32_t h=2166136261u;
    for(unsigned i=4;i<270;i++){
        if(i>=236&&i<268)continue;
        int skip=0;for(unsigned k=0;k<sizeof padding;k++)if(i==padding[k])skip=1;
        if(!skip)h=(h^LD8(a+i))*16777619u;
    }return h;
}
static int clock_context(uint32_t *q,uint32_t *data,uint32_t *rate){
    *q=LD32(0x1a8ad90u);uint32_t timer=LD32(0x2326764u);
    if(ldn_net_up()||!trace_pointer(*q,6000)||!trace_pointer(timer,108))return 0;
    *data=LD32(*q+164);if(!trace_pointer(*data,272)||LD32(*data+8)!=10125||LD32(*q+224)!=10125)return 0;
    float f;uint32_t bits=LD32(timer+56);memcpy(&f,&bits,4);
    if(!(f>=1.0f&&f<=240.0f))return 0;*rate=(uint32_t)f;if((float)*rate!=f)return 0;
    if(LD8(*q+80)!=2||LD8(*q+85)||LD8(*q+82)||LD8(*q+90)||LD8(*q+92)||LD8(*q+94)||LD8(*q+96)||LD8(*q+45)||LD8(*q+46))return 0;
    return 1;
}
static void clock_end(const char *why){
    if(clock_log){fprintf(clock_log,"end reason=%s phase=%u samples=%u decreased_samples=%u\n",why,clock_phase,clock_samples,clock_decreased);fclose(clock_log);clock_log=NULL;}
    clock_phase=0;LOG("[clock246] %s; export log\n",why);
}
static int clock_decode(const unsigned char*b,uint32_t*w){
    unsigned char copy[CLOCK_BYTES];memcpy(copy,b,CLOCK_BYTES);memset(copy+60,0,4);
    for(unsigned i=0;i<CLOCK_WORDS;i++){w[i]=0;for(unsigned j=0;j<4;j++)w[i]|=(uint32_t)b[4*i+j]<<(8*j);}
    if(w[15]!=port_crc(copy,CLOCK_BYTES)||w[0]!=0x4b435158u||w[1]!=2||w[2]!=CLOCK_BYTES||w[3]!=0x6be3424cu||w[4]!=0x3bfb26afu||w[5]!=10125)return 0;
    if(!w[7]||w[7]>240||w[9]>120*60*w[7]||w[6]<=660*w[7]||w[6]>=w[9]||w[9]-w[6]<2*w[7])return 0;
    for(unsigned i=10;i<15;i++)if(w[i])return 0;return 1;
}
static int clock_save(uint32_t q,uint32_t data,uint32_t rate){
    uint32_t w[CLOCK_WORDS]={0x4b435158u,2,CLOCK_BYTES,0x6be3424cu,0x3bfb26afu,10125,LD32(q+28),rate,clock_hash(data,272),60u*LD8(data+18)*rate};
    unsigned char b[CLOCK_BYTES];for(unsigned i=0;i<CLOCK_WORDS;i++)for(unsigned j=0;j<4;j++)b[4*i+j]=(unsigned char)(w[i]>>(8*j));
    uint32_t crc=port_crc(b,sizeof b);for(unsigned j=0;j<4;j++)b[60+j]=(unsigned char)(crc>>(8*j));
    uint32_t checked[CLOCK_WORDS];if(!clock_decode(b,checked))return 0;
    FILE*f=fopen("quest-clock-checkpoint.tmp","wb");if(!f)return 0;
    int ok=fwrite(b,1,sizeof b,f)==sizeof b;if(fclose(f))ok=0;
    if(!ok){remove("quest-clock-checkpoint.tmp");return 0;}
    remove("quest-clock-checkpoint.bin");return rename("quest-clock-checkpoint.tmp","quest-clock-checkpoint.bin")==0;
}
static int clock_load(void){
    unsigned char b[CLOCK_BYTES];FILE*f=fopen("quest-clock-checkpoint.bin","rb");if(!f)return 0;
    unsigned n=(unsigned)fread(b,1,sizeof b,f);int extra=fgetc(f),error=ferror(f);fclose(f);
    return n==sizeof b&&extra==-1&&!error&&clock_decode(b,clock_source);
}
static int clock_conflict(void){return resource_trial_phase||atomic_load(&retire_on)||retire_conflict()||portable_phase||atomic_load(&portable_request);}
void quest_clock_poll(void){
    int request=atomic_exchange(&clock_request,0);uint32_t q,data,rate;
    if(request){
        if(clock_phase){clock_end("user_cancel");return;}
        clock_log=fopen("quest-clock-trial.txt",request==1?"w":"a");if(!clock_log)return;
        fprintf(clock_log,"clock246 schema=1 quest=10125 request=%d offline-only; timer and cached seconds only; no task initialization or network send\n",request);
        clock_samples=clock_decreased=0;
        if(ldn_net_up()||clock_conflict()){clock_end("refused_online_or_other_trial");return;}
        if(request==1){
            remove("quest-clock-checkpoint.bin");
            if(!clock_context(&q,&data,&rate)||q!=clock_ready_q){clock_end("capture_requires_loaded_offline_quest10125");return;}
            clock_q=q;clock_phase=1;clock_arm=plat_now_ns()+5000000000ull;clock_until=clock_arm+5000000000ull;
            fputs("capture_armed wait=5s; must be more than 11 minutes remaining and at least 2 seconds elapsed\n",clock_log);
        }else{
            uint32_t gc=LD32(0x1a8ca48u);
            if(!trace_pointer(gc,80)||LD8(gc+76)>7||!clock_load()){clock_end("apply_requires_town_and_valid_checkpoint");return;}
            clock_phase=2;clock_boot=0;clock_until=plat_now_ns()+300000000000ull;
            fprintf(clock_log,"apply_armed source_timer=%u rate=%u data_hash=%08x; next normal quest10125 load only\n",clock_source[6],clock_source[7],clock_source[8]);
        }
        fflush(clock_log);
    }
    if(!clock_phase)return;
    if(ldn_net_up()||clock_conflict()){clock_end("aborted_online_or_other_trial");return;}
    uint64_t now=plat_now_ns();if(now>=clock_until){clock_end("deadline");return;}
    if(clock_phase==2)return;
    uint32_t gc=LD32(0x1a8ca48u);
    if(!trace_pointer(gc,80)||LD8(gc+76)!=255||!clock_context(&q,&data,&rate)||q!=clock_q){clock_end("context_changed");return;}
    if(clock_phase==1){
        if(now<clock_arm)return;
        fprintf(clock_log,"capture timer=%u rate=%u data_hash=%08x\n",LD32(q+28),rate,clock_hash(data,272));
        clock_end(clock_save(q,data,rate)?"checkpoint_saved_no_guest_writes":"capture_failed_or_timer_not_eligible");return;
    }
    if(now>=clock_next){
        clock_next=now+100000000ull;uint32_t value=LD32(q+28);++clock_samples;
        if(value>clock_last){fprintf(clock_log,"timer_increased previous=%u now=%u\n",clock_last,value);clock_end("restored_then_overwritten");return;}
        if(value<clock_last)++clock_decreased;clock_last=value;
        fprintf(clock_log,"follow sample=%u timer=%u elapsed_units=%u cached_seconds=%u\n",clock_samples,value,clock_initial-value,LD16(q+48));fflush(clock_log);
    }
    if(now>=clock_arm)clock_end(clock_decreased?"cross_initialization_clock_restore_verified":"clock_did_not_advance");
}
static void clock_before_boot(uint32_t boot){
    if(!trace_pointer(boot,204))return;
    if(LD32(boot+200)>=16)return;
    clock_ready_q=0;
    if(clock_phase==1||clock_phase==3){clock_end("new_load_started");return;}
    if(clock_phase==2){if(!clock_boot)clock_boot=boot;else if(clock_boot!=boot)clock_end("loading_object_changed");}
}
static void clock_after_boot(uint32_t boot,uint32_t result){
    if(result!=1)return;
    uint32_t q,data,rate;if(!clock_context(&q,&data,&rate)){if(clock_phase==2)clock_end("completed_load_ineligible");return;}
    clock_ready_q=q;
    if(clock_phase!=2||clock_boot!=boot)return;
    uint32_t hash=clock_hash(data,272),limit=60u*LD8(data+18)*rate,current=LD32(q+28);
    unsigned refusal=(ldn_net_up()?1u:0u)|(clock_conflict()?2u:0u)|(rate!=clock_source[7]?4u:0u)|(hash!=clock_source[8]?8u:0u)|(limit!=clock_source[9]?16u:0u)|(current<clock_source[6]?32u:0u);
    fprintf(clock_log,"destination_compare refusal_bits=%u source_rate=%u rate=%u source_scalar_hash=%08x scalar_hash=%08x source_limit=%u limit=%u source_timer=%u timer=%u\n",refusal,clock_source[7],rate,clock_source[8],hash,clock_source[9],limit,clock_source[6],current);
    if(refusal){clock_end("incompatible_destination");return;}
    fprintf(clock_log,"commit_planned before_timer=%u source_timer=%u rate=%u; boot_complete=1\n",LD32(q+28),clock_source[6],rate);
    if(fflush(clock_log)||ferror(clock_log)){clock_end("log_failed_before_commit");return;}
    unsigned char before[6000];memcpy(before,G2H(q),sizeof before);
    ST32(q+28,clock_source[6]);ST16(q+48,clock_source[6]/rate);
    unsigned unexpected=0;for(unsigned i=0;i<sizeof before;i++)if(!(i>=28&&i<32)&&!(i>=48&&i<50)&&before[i]!=LD8(q+i))++unexpected;
    int exact=LD32(q+28)==clock_source[6]&&LD16(q+48)==clock_source[6]/rate;
    fprintf(clock_log,"applied_once timer=%u cached_seconds=%u exact=%d unexpected_task_bytes=%u\n",LD32(q+28),LD16(q+48),exact,unexpected);fflush(clock_log);
    if(!exact||unexpected){clock_end("commit_verification_failed");return;}
    clock_phase=3;clock_q=q;clock_initial=clock_last=clock_source[6];clock_arm=plat_now_ns()+5000000000ull;clock_until=clock_arm+1000000000ull;clock_next=0;
}
