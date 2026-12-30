enum GestureOperation667 { Hold667, Immediate667, Release667, Swipe667, ImmediateHold667, HoldRelease667 };
enum GestureTrigger667 { Normal667, Toggle667, Repeat667, Valor667, Direction667, ValorDirection667, PreInput667, PreInputAxis667 };
enum GestureKey667 { Lance667=51, Sword667, Axe667 };

struct GestureParts667 { int operation, key, trigger; };
static const char *const gestureOperations667[]={"长按","立即","松手后","连续划动","立即后长按","按住+松手"};
static const char *const gestureTriggers667[]={
    "普通","持续按","连发","勇气纳刀输入","左摇杆方向","勇气纳刀输入左摇杆方向","预输入","预输入左摇杆方向"
};
static const char *const gestureKeys667[]={
    "R","L","ZR","ZL","A","B","X","Y","L3","R3","+","-",
    "十字键上","十字键下","十字键左","十字键右","关闭","X+A","R+X+A","R+X","R+A","R+B",
    "狩技1","狩技2","狩技3","R+A+B","R+Y"
};

static const char *gestureKeyName667(int key) {
    if (key >= 0 && key < IM_ARRAYSIZE(gestureKeys667)) return gestureKeys667[key];
    switch (key) {
    case Lance667: return "长枪防御前进";
    case Sword667: return "片手剑后撤步";
    case Axe667: return "盾斧侧跳";
    case SW_GYRO615: return "远程瞄准陀螺仪开关";
    case KEY_NORMAL_GYRO: return "常态陀螺仪开关";
    case SW_PAUSE664: return "离线暂停";
    default: return "";
    }
}

static GestureParts667 gestureParts667(int action, int slot) {
    if (swipe_custom(action)) return {swipe_operation(action),swipe_key(action),swipe_trigger(action)};
    const int normal = slot>=0 && slot!=8 && slot!=9 && slot%2==0 ? Release667 : Immediate667;
    if (action <= SW_RY559) return {normal,action,Normal667};
    if (action >= SW_DX561 && action <= SW_UPB561)
        return {action<SW_UPX561?Immediate667:Release667,Lance667+(action-SW_DX561)%3,Direction667};
    switch (action) {
    case SW_HOLDXA559: return {Hold667,SW_XA556,Normal667};
    case SW_TOGGLE_R566: return {Immediate667,0,Toggle667};
    case SW_TOGGLE_ZL570: return {Immediate667,3,Toggle667};
    case SW_PRE_R569: return {normal,0,Valor667};
    case SW_PRE_X569: return {normal,6,Valor667};
    case SW_PRE_A569: return {normal,4,Valor667};
    case SW_PRE_XA569: return {normal,SW_XA556,Valor667};
    case SW_PRE_RB569: return {normal,SW_RB556,Valor667};
    case SW_PRE_RX569: return {normal,SW_RX556,Valor667};
    case SW_PRE_STICK579: return {normal,SW_XA556,ValorDirection667};
    case SW_STICK_XA581: return {normal,SW_XA556,Direction667};
    case SW_ARC_RX569: return {Swipe667,SW_RX556,Normal667};
    case SW_ARC_RA569: return {Swipe667,SW_RA556,Normal667};
    case SW_PRE_HOLD_X617: return {Hold667,6,Valor667};
    case SW_HOLD_X617: return {Hold667,6,Normal667};
    case SW_RAPID_A656: return {Hold667,4,Repeat667};
    default: return {Immediate667,action,Normal667};
    }
}

static std::string gestureActionName667(int value,int slot) {
    const auto parts=gestureParts667(value,slot);
    std::string name=gestureKeyName667(parts.key);
    if (slot >= 0) return name;
    if (swipe_custom(value) || parts.operation==Swipe667)
        return name+" · "+gestureOperations667[parts.operation]+" · "+gestureTriggers667[parts.trigger];
    if (parts.trigger==Repeat667) return "A连发";
    if (parts.key>=Lance667 && parts.key<=Axe667)
        return name+" · "+(parts.operation==Immediate667?"立即":"松手后");
    if (parts.trigger==Direction667) return name+"左摇杆方向";
    if (parts.trigger==ValorDirection667) return std::string("勇气纳刀输入")+name+"左摇杆方向";
    if (parts.trigger==Valor667)
        return std::string("勇气纳刀输入")+name+(parts.operation==Hold667?"按住":"");
    if (parts.trigger==Toggle667) return "持续按"+name;

    if (parts.operation==Hold667) return "长按"+name;
    return name;
}

static int gestureDimension667(GestureParts667 p,int column) {
    return column==0?p.operation:column==1?p.key:p.trigger;
}

static int gestureCandidate667(int column,int value) {
    auto parts=gestureParts667(s.gestureAction,s.gestureSlot);
    if (column==0) parts.operation=value;
    if (column==1) parts.key=value;
    if (column==2) parts.trigger=value;
    return swipe_encode(parts.operation,parts.key,parts.trigger);
}

static void swipeChoice561(std::vector<Row>& rows,const char *id,const char *label,int current,int slot,
                           std::function<void(int)> set,const char *key=nullptr) {
    action(rows,id,label,[current,slot,title=std::string(label),set]() {
        s.gestureAction=current;
        s.gestureSlot=slot;
        s.gestureTitle=title;
        s.gestureHelpOpen=false;
        s.gestureCommit=set;
        const auto parts=gestureParts667(current,slot);
        push(View::GesturePicker667,"gesture.pick.1."+std::to_string(parts.key));
    });
    rows.back().value=gestureActionName667(current,slot);
    rows.back().menu=true;
    if (key) rows.back().key=key;
}

static void gesturePickerRows667(std::vector<Row>& rows) {
    action(rows,"gesture.pick.help","?",[](){
        s.gestureHelpOpen=!s.gestureHelpOpen;
        focus("gesture.pick.help");
    });
    if (s.gestureHelpOpen) return;
    const auto current=gestureParts667(s.gestureAction,s.gestureSlot);
    auto option=[&](int column,int value,const char *name) {
        const int candidate=gestureCandidate667(column,value);
        std::string id="gesture.pick."+std::to_string(column)+"."+std::to_string(value);
        action(rows,id.c_str(),name,[candidate]() { if(candidate>=0)s.gestureAction=candidate; },candidate>=0);
        rows.back().wide=column+1;
        rows.back().current=gestureDimension667(current,column)==value;
    };
    for (int i=0;i<IM_ARRAYSIZE(gestureOperations667);++i) option(0,i,gestureOperations667[i]);
    for (int key:{16,6,7,4,5,0,2,9,1,3,8,11,10,12,13,14,15,17,18,25,19,20,21,26,22,23,24,
                  int(Lance667),int(Sword667),int(Axe667),int(SW_GYRO615),int(KEY_NORMAL_GYRO),int(SW_PAUSE664)})
        option(1,key,gestureKeyName667(key));
    for (int i=0;i<IM_ARRAYSIZE(gestureTriggers667);++i) option(2,i,gestureTriggers667[i]);
    action(rows,"gesture.pick.apply","确定",[](){
        const auto commit=s.gestureCommit;
        const int value=swipe_key(s.gestureAction)==SW_OFF556 ? SW_OFF556 : s.gestureAction;
        if(commit && swipe_allowed569(s.gestureSlot,value))commit(value);
        pop();
    });
}
