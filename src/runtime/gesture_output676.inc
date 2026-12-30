// Slots 0..13 use the layout indices. Edges and volume keys own 14..17.
static bool valorTrigger716(int action){
    return swipe_trigger(action)==TR_VALOR || swipe_trigger(action)==TR_VALOR_AXIS;
}
// Older settings can store a preset rather than an encoded gesture.
static int immediateYValorBinding762(int action) {
    if (action >= SW_PRE_R569 && action <= SW_PRE_RX569) {
        static const int keys[] = {0, 6, 4, SW_XA556, SW_RB556, SW_RX556};
        return swipe_encode(OP_NOW, keys[action - SW_PRE_R569], TR_VALOR);
    }
    if (action == SW_PRE_STICK579) return swipe_encode(OP_NOW, SW_XA556, TR_VALOR_AXIS);
    if (action == SW_PRE_HOLD_X617) return swipe_encode(OP_HOLD, 6, TR_VALOR);
    return action;
}
static bool longYValor761(const State &s, const Finger &f, int action) {
    return s.in_quest && f.kind == F_BUTTON && f.radial && f.ctl == C_SHEATHE &&
           f.radial_stage != 0 && f.longYBeforeSwipe761 && valorTrigger716(action);
}
static bool preTrigger719(int action){
    int trigger=swipe_trigger(action);
    return trigger==TR_PREINPUT || trigger==TR_PREINPUT_AXIS;
}
static bool guardMove764(int key) { return key >= KEY_LANCE && key <= KEY_AXE; }
static void startOutput(GestureOutput &out,int action,float dx,float dy,uint64_t now) {
    if (out.action==action && out.pending && (preTrigger719(action) || valorTrigger716(action)))return;
    if (out.action != action) out = GestureOutput{};
    out.action = action;
    out.pending = true;
    out.releaseChord = 0;
    out.waiting=false;
    out.queuedHunter=0;
    out.settleSource=false;
    out.deadline = now + 1500*MS;
    out.valorEntered=out.valorReleased=false;
    out.valorImmediate761=false;
    out.x=out.y=0;
    const int key = swipe_key(action);
    if(swipe_trigger(action)==TR_PREINPUT && !guardMove764(key))return;
    float length = hypotf(dx,dy);
    if (length > .001f) {
        out.x = int(roundf(32767.f*dx/length));
        out.y = int(roundf(32767.f*dy/length));
    }
}

static void beginGesture(State &s,Finger &f,int slot,int action,float x,float y,bool up,uint64_t now,
                         bool immediateValor = false) {
    f.customSlot = slot+1;
    f.customAction = action;
    f.swipeSign = x < f.x0 ? -1 : 1;
    f.swipePeak = x;
    int operation=swipe_operation(action);
    if(operation==OP_HOLD_RELEASE && !up && !immediateValor)return;
    if(operation==OP_UP && !up && !valorTrigger716(action))return;
    auto &out=s.outputs[slot];
    if(preTrigger719(action)){
        if(out.pending && out.action==action)return;
        // Repeating a buffered gesture must not replay its first button.
        const auto &window=s.preInput[swipe_key(action)];
        if(window.delivered && window.hunter && window.hunter==weapon_hunter() &&
           window.action==weapon_action(window.hunter) && window.table==preinput_table721(window.hunter) &&
           weapon_command_frame714(window.hunter)+1.f>=window.frame)return;
    }
    startOutput(out,action,x-f.x0,f.y0-y,now);
    out.valorImmediate761 = immediateValor;
    if(operation==OP_HOLD_RELEASE && f.radial && !immediateValor)out.releaseChord=finger_buttons(f);
    if(operation==OP_NOW_HOLD && preTrigger719(action) && f.kind==F_BUTTON &&
       !guardMove764(swipe_key(action))){
        out.source=finger_buttons(f);
        if(preTrigger719(action) && s.in_quest){
            out.queuedHunter=weapon_hunter();
            out.sourceAction=weapon_action(out.queuedHunter);
            out.sourceTable=preinput_table721(out.queuedHunter);
            out.settleSource=out.queuedHunter!=0;
            out.settleSample=combowin_input_updates();
        }
        out.sourceReleased=false;
        out.afterSource=now+MIN_PRESS;
        tap_due(out.source);
    }
    else if(operation==OP_NOW_HOLD && !valorTrigger716(action) && f.kind==F_BUTTON &&
            !guardMove764(swipe_key(action))){
        uint64_t source=f.ctl==C_SHEATHE?B(BTN_Y):f.ctl==C_HEAVY?B(BTN_A):B(BTN_X);
        if(!(gestureMask556(swipe_key(action))&source)){
            pulse(s,source,MIN_PRESS);
            out.afterSource=now+MIN_PRESS;
        }
    }
}

static void trackGesture(State &s,Finger &f,float x,float y,bool up,uint64_t now) {
    int slot = f.customSlot-1;
    int op = swipe_operation(f.customAction);
    if (s.outputs[slot].valorImmediate761 && valorTrigger716(f.customAction)) return;
    if(op==OP_UP && valorTrigger716(f.customAction)){
        auto &out=s.outputs[slot];
        float dx=x-f.x0,dy=f.y0-y,length=hypotf(dx,dy);
        if(length>.001f && out.pending){
            out.x=int(roundf(32767.f*dx/length));
            out.y=int(roundf(32767.f*dy/length));
        }
        return;
    }
    if (op==OP_UP && up)
        startOutput(s.outputs[slot],f.customAction,x-f.x0,f.y0-y,now);
    if (op==OP_HOLD_RELEASE && up)
        beginGesture(s,f,slot,f.customAction,x,y,true,now);
    if (op!=OP_SWIPE || up) return;
    float delta = x-f.swipePeak;
    if (delta*f.swipeSign>0) f.swipePeak=x;
    if (delta*f.swipeSign > -.035f*s.h) return;
    f.swipeSign = -f.swipeSign;
    f.swipePeak = x;
    if (f.kind==F_ARC543) {
        int next = delta>0 ? 9 : 8;
        int action = config_live_gesture556(next);
        if (swipe_custom(action) && swipe_operation(action)==OP_SWIPE) {
            slot=next;
            f.customSlot=next+1;
            f.customAction=action;
        } else if (action==SW_ARC_RX569 || action==SW_ARC_RA569) {
            slot=next;
            f.customSlot=next+1;
            f.customAction=swipe_encode(OP_SWIPE,action==SW_ARC_RX569 ? SW_RX556 : SW_RA556,TR_NORMAL);
        } else return;
        arcFeedback680();
        s.arcStart543=now;
        s.arcDir543=f.swipeSign;
    }
    startOutput(s.outputs[slot],f.customAction,delta,0,now);
}

static int currentBinding(int slot) {
    if (slot<14) {
        int action=radialBinding723(slot);
        if (action==SW_ARC_RX569 || action==SW_ARC_RA569)
            return swipe_encode(OP_SWIPE,action==SW_ARC_RX569 ? SW_RX556 : SW_RA556,TR_NORMAL);
        return action;
    }
    if (slot<16) return (slot==14 ? config_live_edge_button() : config_live_left_edge_button())-1;
    return config_volume614(slot-16);
}

// Follow the game's current command family and rearm only when its window changes.
static bool gesturePreInputReady(State &s,int key,uint64_t keys,bool art,bool pending){
    auto &window=s.preInput[key];
    const uint32_t hunter=s.in_quest?weapon_hunter():0;
    if(!hunter){
        window={};
        window.blocked=s.in_quest;
        return pending && !window.blocked;
    }
    if(!pending && !window.delivered)return false;
    const uint32_t action=weapon_action(hunter);
    const float frame=weapon_command_frame714(hunter);
    const int family=family583(keys,art?key-SW_ART1556:-1);

    const unsigned table=preinput_table721(hunter);
    const bool blocked=preinput_blocked721(hunter,family,key);
    if(window.hunter!=hunter || window.action!=action || window.table!=table ||
       (frame>=0 && frame+1.f<window.frame) || (blocked && !window.blocked))
        window.delivered=false;
    window.hunter=hunter;
    window.action=action;
    window.table=table;
    window.frame=frame;
    window.blocked=blocked;
    return pending && !blocked && !window.delivered;
}

static uint64_t sampleGestures(State &s,uint64_t now,bool active,int *lx,int *ly,bool &neutralPre716) {
    uint64_t result=0;
    bool held[18]={};
    for (const auto &f:s.f)
        if (f.kind!=F_NONE && !f.done && f.customSlot>0 && f.customSlot<=16)
            held[f.customSlot-1]=true;
    for (int slot=0; slot<18; ++slot) {
        auto &out=s.outputs[slot];
        if (!out.action) continue;
        int binding = currentBinding(slot);
        if (out.valorImmediate761) binding = immediateYValorBinding762(binding);
        if (!active || (slot<16 && !g_visible) || out.action!=binding) {
            out=GestureOutput{};
            continue;
        }
        int key=swipe_key(out.action);
        int trigger=swipe_trigger(out.action);
        int operation=swipe_operation(out.action);
        bool contact=slot>=16 ? out.pressed : held[slot];
        bool special=key==SW_GYRO615 || key==SW_PAUSE664 || key==KEY_NORMAL_GYRO;
        bool art=key>=SW_ART1556 && key<=SW_ART3556;
        bool move=guardMove764(key);
        static constexpr int guardFaces[] = {BTN_X, BTN_A, BTN_B};
        uint64_t keys = move ? B(BTN_R) | B(guardFaces[key - KEY_LANCE]) : gestureMask556(key);
        if(out.pending && out.source){
            if(now<out.afterSource){
                result|=out.source;
                continue;
            }
            if(!out.sourceReleased){
                out.sourceReleased=true;
                out.sourceSample=combowin_input_updates();
                out.sourceReleaseTime=now;
                continue;
            }
            if(combowin_input_updates()==out.sourceSample && now-out.sourceReleaseTime<50*MS)continue;
            out.source=0;
            out.settleSample=combowin_input_updates();
            out.deadline=now+1500*MS;
        }
        if (out.pending && !out.valorImmediate761 && (trigger==TR_VALOR || trigger==TR_VALOR_AXIS)) {
            if (now>out.deadline) { out=GestureOutput{}; continue; }
            int binding=key==SW_XA556 ? 1 : key==0 ? 2 : 0;
            const int gate=valor_gate575(weapon_hunter(),binding,0);
            if(!out.valorReleased){
                if(gate)out.valorEntered=true;
                if(!gate && out.valorEntered){out={};continue;}
                if(gate!=2 || (operation==OP_UP && contact)){
                    result|=B(BTN_Y);
                    continue;
                }
                out.valorReleased=true;
                out.valorSample=combowin_input_updates();
                out.valorReleaseTime=now;
                continue;
            }
            if(combowin_input_updates()==out.valorSample && now-out.valorReleaseTime<50*MS)continue;
        }
        if(out.pending && now<out.afterSource)continue;
        if(preTrigger719(out.action)){
            if(out.pending && !out.queuedHunter && s.in_quest)out.queuedHunter=weapon_hunter();
            if(out.pending && out.queuedHunter && (!s.in_quest || out.queuedHunter!=weapon_hunter())){
                out={};
                continue;
            }
            // An immediate source can still be in the game's chord decoder.
            // Do not dispatch the next key against the previous idle table.
            if(out.pending && out.settleSource){
                const bool same=weapon_action(out.queuedHunter)==out.sourceAction &&
                                preinput_table721(out.queuedHunter)==out.sourceTable;
                if(same && now<out.deadline &&
                   (weapon_chord_pending720() || combowin_input_updates()-out.settleSample<2))continue;
                out.settleSource=false;
            }
            const bool due=gesturePreInputReady(s,key,keys,art,out.pending);
            auto &window=s.preInput[key];
            if(out.pending && window.blocked){
                if(!out.waiting)fprintf(stderr,"[Xth] pre721 wait slot=%d key=%d action=%x table=%u frame=%.1f\n",slot,key,window.action,window.table,window.frame);
                out.waiting=true;
                continue;
            }
            if(due && ((move ? keys & ~B(BTN_R) : keys) & s.previous583))continue;
            if(due)fprintf(stderr,"[Xth] pre721 send slot=%d key=%d action=%x table=%u frame=%.1f axis=%d waited=%d\n",slot,key,window.action,window.table,window.frame,trigger==TR_PREINPUT_AXIS,out.waiting);
            if(out.pending && !due){
                out.pending=false;
                // A repeated gesture in this window must not start a fresh hold.
                out.until=0;
                out.started=false;
            }
            if(due && window.hunter){
                window.delivered=true;
                out.preSample=combowin_input_updates();
            }
        }
        if (move) {
            if (out.pending && now <= out.deadline) {
                const bool drawn = slot < 4 || slot == 10 || slot == 11;
                queueGuardDirection765(s, key, out.x, out.y, drawn, now);
            }
            out = {};
            continue;
        }
        bool fire=out.pending;
        if (fire) {
            out.pending=false;
            out.started=true;
            if (special) toggle570(s,key);
            if (trigger==TR_TOGGLE) out.latched=!out.latched;
            out.until=now+MIN_PRESS;
            if (trigger==TR_REPEAT) out.repeat={};
        }
        bool down=out.latched || now<out.until || ((operation==OP_HOLD || operation==OP_NOW_HOLD) && contact && (!preTrigger719(out.action) || out.started));
        // A slow game update may span the whole host-side tap.
        if(preTrigger719(out.action) && out.started && s.in_quest &&
           now<out.until+180*MS && out.preSample==combowin_input_updates())down=true;
        if (trigger==TR_TOGGLE) down=out.latched;
        if (trigger==TR_REPEAT) {
            bool repeating=fire || (operation!=OP_UP && contact);
            uint32_t sample=combowin_input_updates();
            // Let the game sample both edges even when the host polls faster.
            bool advance=slot<16 || fire || !repeating || sample!=out.repeatSample ||
                         now-out.repeatChanged>=40*MS;
            bool before=out.repeat.down;
            down=advance ? out.repeat.update(repeating,now) : before;
            if (down!=before) {
                out.repeatSample=sample;
                out.repeatChanged=now;
            }
        }
        if (!down) continue;
        if(preTrigger719(out.action))neutralPre716=true;
        const bool sendsDirection=trigger==TR_AXIS || trigger==TR_VALOR_AXIS || trigger==TR_PREINPUT_AXIS;
        const bool staleDrawnSlot=s.in_quest && slot<4 && !swipe_drawn601();
        if (sendsDirection && (!staleDrawnSlot || trigger==TR_VALOR_AXIS || trigger==TR_PREINPUT_AXIS)) {
            *lx=out.x;
            *ly=out.y;
        }
        if (art && s.in_quest && presence_in_quest() && s.detected_weapon!=15 &&
            weapon_art_ready545(key-SW_ART1556))
            keys=weapon_art_buttons(key-SW_ART1556);
        if(operation==OP_HOLD_RELEASE && now<out.until)keys|=out.releaseChord;
        if (fire && keys && slot!=8 && slot!=9) tap_due(keys);
        result |= keys;
    }
    return result;
}
