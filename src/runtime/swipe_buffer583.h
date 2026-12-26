// Included after Pulse and State. Buffer only synthetic swipe inputs.
static int family583(uint64_t buttons,int slot){
    if(slot>=0)return 4;
    if(buttons&B(BTN_Y))return 3;
    if(buttons&B(BTN_B))return 2;
    if(buttons&(B(BTN_X)|B(BTN_A)|B(BTN_R)))return 1;
    return 0;
}
static void arm583(Pulse &p,int slot=-1,uint64_t held=0,bool pre=false){
    const uint32_t h=weapon_hunter();
    p.duration583=p.until-p.from;
    p.held583=held;
    p.slot583=slot;
    p.family583=pre?0:family583(p.buttons,slot);
    p.hunter583=h;
    p.wait583=true;
    float gap=0;
    if(h && p.family583 && weapon_type()!=15){
        p.action583=swipe_window583(h,p.family583,&gap);
        if(gap<=0 || gap>48)p.action583=0;
    }
    p.until=p.from+(p.action583?900:300)*MS;
}
// Keep chords atomic and preserve an intentionally held source. The input
// reader must see a release before it sees another press of the same key.
static void prepare583(Pulse &p,uint32_t h,uint64_t now,uint64_t blocked,uint64_t previous){
    if(!p.wait583 || now<p.from)return;
    if(now>=p.until || (p.hunter583 && h!=p.hunter583)){p={};return;}
    if(p.action583){
        float gap;
        if(swipe_window583(h,p.family583,&gap)!=p.action583){p={};return;}
        if(gap>0)return;
    }
    if(p.slot583>=0 && (!weapon_art_ready545(p.slot583) || !presence_in_quest())){p={};return;}
    if(p.buttons&blocked)return;
    const uint64_t fresh=p.buttons & ~p.held583;
    if(!p.released583 && (fresh&previous)){
        p.released583=true;p.poll583=combowin_input_updates();p.release583=now;
        return;
    }
    if(p.released583 && p.poll583==combowin_input_updates() && now-p.release583<50*MS)return;
    if(p.action583 || p.released583)
        fprintf(stderr,"[Xth] swipe583 keys=%llx table=%u wait=%llu ms\n",
            (unsigned long long)p.buttons,p.action583&65535,(unsigned long long)((now-p.from)/MS));
    p.wait583=false;
    p.from=now;
    p.until=now+p.duration583;
}
