#include "gesture_stance708.inc"

static void gesture_stance_icon(ImDrawList *draw,ImVec2 center,float unit,bool drawn,
                                ImU32 figure,ImU32 blade){
    const GestureStanceSpan *spans=drawn?stance_drawn:stance_sheathed;
    size_t count=drawn?IM_ARRAYSIZE(stance_drawn):IM_ARRAYSIZE(stance_sheathed);
    // Match the approved phone preview. The torso ends on the inner lower rim.
    constexpr float torsoBottom=108.9f;
    const float x=center.x-(3.39f+12.f/9.13f)*unit;
    const float baseline=center.y+(49.f/9.13f)*unit;
    const float dx=8.43f*1.32f*unit/64.f;
    const float dy=23.63f*1.32f*unit/180.f;
    auto y=[&](float source){
        // Compress only the part of the sheathed blade that extends below the torso.
        float slope=!drawn && source>torsoBottom?(1.06f/9.13f)*unit:dy;
        return baseline+(source-torsoBottom)*slope;
    };
    for(size_t i=0;i<count;++i){
        const auto &span=spans[i];
        ImU32 color=((span.blade?blade:figure)&0x00ffffffu)|(ImU32(span.alpha)<<24);
        draw->AddRectFilled({x+span.x0*dx,y(span.y0)},{x+span.x1*dx,y(span.y1)},color);
    }
}

static void gesture_board659(std::vector<Row>& rows,float width,bool passive){
    auto *w=ImGui::GetCurrentWindow();
    auto *d=w->DrawList;
    auto *font=ImGui::GetFont();
    ImVec2 origin=ImGui::GetCursorScreenPos();
    float col=width/3.f;
    float u=std::max(1.f,std::min(col/100.f,ImGui::GetContentRegionAvail().y/121.f));
    float line=std::max(1.f,u*.65f);
    const ImU32 gold=IM_COL32(250,194,91,255),cyan=IM_COL32(93,216,241,255),white=IM_COL32(255,247,222,255);
    auto label=[&](float x,float y,float size,float room,ImU32 color,const char *str){
        float fs=u*size;
        float len=font->CalcTextSizeA(fs,FLT_MAX,0,str).x;
        if(len>room*u) fs*=room*u/len;
        auto ext=font->CalcTextSizeA(fs,FLT_MAX,0,str);
        d->AddText(font,fs,{x-ext.x*.5f,y-ext.y*.5f},color,str);
    };
    d->AddRectFilled(origin,{origin.x+width,origin.y+120*u},IM_COL32(12,21,31,255),3*u);
    if (s.gestureBoardHelp) {
        const char *const instructions[] = {
            "1. 在游戏里按住设过组合键的 X、Y 或 A，手指别松开。",
            "2. 圈内：划出按键边缘，停在蓝圈里面。圈外：继续划过蓝圈边缘。",
            "3. 设为「立即」就划到位置出键。设为「松手后」就划到位置再松手。设为「长按」就划到位置后继续按住。",
            "拔刀、收刀各用自己的设置。比如拔刀时 X 圈外设了 X+A，就在拔刀时按住 X，划过蓝圈出招。"
        };
        const float padding = 7*u;
        const float panelWidth = std::min(width - 8*u, 235*u);
        const float wrap = panelWidth - 2*padding;
        float size = 6*u, textHeight;
        do {
            textHeight = 0;
            for (const char *line : instructions)
                textHeight += font->CalcTextSizeA(size, FLT_MAX, wrap, line).y + 2*u;
            if (textHeight <= 80*u) break;
            size *= .9f;
        } while (size > 3*u);
        const float height = textHeight + 2*padding + 16*u;
        const ImVec2 min(origin.x + (width-panelWidth)*.5f, origin.y + (120*u-height)*.5f);
        const ImVec2 max(min.x+panelWidth, min.y+height);
        d->AddRectFilled(min,max,IM_COL32(25,28,35,255),6*u);
        d->AddRect(min,max,gold,6*u,0,line);
        float y = min.y + padding;
        for (const char *paragraph : instructions) {
            d->AddText(font,size,{min.x+padding,y},white,paragraph,nullptr,wrap);
            y += font->CalcTextSizeA(size,FLT_MAX,wrap,paragraph).y + 2*u;
        }
        const ImRect close({max.x-padding-39*u,y},{max.x-padding,y+12*u});
        ImGui::SetCursorScreenPos(close.Min);
        const bool hit = ImGui::InvisibleButton("gesture-help-close",close.GetSize());
        s.targets.push_back({"gesture-help",close.GetCenter(),true});
        if (s.focus == "gesture-help") own_focus(w,w->GetID("gesture-help-close"),close);
        d->AddRectFilled(close.Min,close.Max,IM_COL32(68,45,24,255),3*u);
        d->AddRect(close.Min,close.Max,gold,3*u);
        label(close.GetCenter().x,close.GetCenter().y,5.5f,35,white,"关闭说明");
        ImGui::SetCursorScreenPos(origin);
        ImGui::Dummy({width,120*u});
        if (hit && !passive && !s.swallow) rows.front().activate();
        return;
    }
    std::function<void()> activate;
    auto button=[&](int slot,float cx,float cy,int band,bool right){
        auto key="gesture."+std::to_string(slot);
        auto it=std::find_if(rows.begin(),rows.end(),[&](const Row& r){return r.id==key;});
        if(it==rows.end())return;
        Row& r=*it;
        ImRect box(cx-18*u,cy-7*u,cx+18*u,cy+7*u);
        ImGui::SetCursorScreenPos(box.Min);
        ImGui::PushID(r.id.c_str());
        ImGuiID id=w->GetID("pick");
        bool hit=ImGui::InvisibleButton("pick",box.GetSize());
        ImGui::PopID();
        bool selected=(passive?s.dropdown.row:s.focus)==r.id;
        if(selected && passive){s.dropdown.anchor=box;s.dropdown.anchored=true;}
        if(selected && !passive)own_focus(w,id,box);
        if(ImGui::IsItemHovered()&&!passive){s.hovered=r.id;s.pointing=true;}
        s.targets.push_back({r.id,box.GetCenter(),r.enabled});
        bool blue=band==2;
        ImU32 edge=blue?cyan:gold;
        ImU32 fill=ImGui::IsItemActive()?IM_COL32(124,86,40,255):
            blue?IM_COL32(15,48,67,255):IM_COL32(61,37,19,255);
        float radius=(band?6.f:3.f)*u;
        d->AddRectFilled(box.Min,box.Max,fill,radius);
        d->AddRect(box.Min,box.Max,selected?white:edge,radius,0,selected?line*1.8f:line);
        if(!band){
            float sign=right?1.f:-1.f,y=cy-3*u;
            d->AddLine({cx-9*u,y},{cx+9*u,y},gold,line*1.6f);
            float x=cx+sign*10*u;
            d->AddTriangleFilled({x,y},{x-sign*3*u,y-2*u},{x-sign*3*u,y+2*u},gold);
            label(cx,cy+2.6f*u,5.1f,33,white,r.value.c_str());
        }else{
            d->AddRect({box.Min.x+1.45f*u,box.Min.y+1.45f*u},
                       {box.Max.x-1.45f*u,box.Max.y-1.45f*u},
                       (edge & 0x00ffffffu) | 0x68000000u,4.55f*u,0,line*.7f);
            gesture_stance_icon(d,{cx-11.22f*u,cy},u,right,white,edge);
            label(cx+5*u,cy-2.55f*u,4.1f,22,edge,
                  blue?(right?"拔刀 · 圈外":"收刀 · 圈外"):(right?"拔刀 · 圈内":"收刀 · 圈内"));
            label(cx+5*u,cy+2.55f*u,4.9f,22,white,r.value.c_str());
        }
        if(hit&&!passive&&r.enabled&&!s.swallow){focus(r.id);activate=r.activate;}
    };
    // Each pair starts at the inner action. Outer actions immediately follow.
    const int slots[3][2]={{4,0},{12,10},{6,2}};
    const char *keys[]={"X","Y","A"};
    for(int i=0;i<3;++i){
        float x=origin.x+(i+.5f)*col,y=origin.y+49*u;
        ImVec2 center(x,y);
        d->AddCircleFilled(center,46*u,IM_COL32(19,44,61,255),96);
        d->AddCircle(center,46*u,cyan,96,line);
        if(i==0){
            d->PathArcTo(center,40*u,1.28f*IM_PI,1.72f*IM_PI,48);
            d->PathStroke(IM_COL32(88,146,255,255),0,4*u);
        }
        d->AddCircleFilled(center,13*u,IM_COL32(61,40,22,255),64);
        d->AddCircle(center,13*u,gold,64,line*1.5f);
        d->AddCircle(center,11.6f*u,IM_COL32(157,111,49,255),64,line*.5f);
        label(x,y,16,20,white,keys[i]);
        for(int side=0;side<2;++side){
            float bx=x+(side?19:-19)*u;
            if(!i)button(8+side,bx,y-22*u,0,side);
            button(slots[i][side],bx,y+19*u,1,side);
            button(slots[i][side]+1,bx,y+57*u,2,side);
        }
    }
    const ImRect help({origin.x+width-19*u,origin.y+3*u},
                      {origin.x+width-3*u,origin.y+19*u});
    ImGui::SetCursorScreenPos(help.Min);
    const bool helpHit = ImGui::InvisibleButton("gesture-help-open",help.GetSize());
    s.targets.push_back({"gesture-help",help.GetCenter(),true});
    const bool helpFocused = s.focus == "gesture-help";
    if (helpFocused && !passive) own_focus(w,w->GetID("gesture-help-open"),help);
    d->AddRectFilled(help.Min,help.Max,IM_COL32(61,37,19,255),4*u);
    d->AddRect(help.Min,help.Max,helpFocused ? white : gold,4*u,0,line);
    label(help.GetCenter().x,help.GetCenter().y,9,14,white,"?");
    if (helpHit && !passive && !s.swallow) activate = rows.front().activate;
    ImGui::SetCursorScreenPos(origin);
    ImGui::Dummy({width,120*u});
    if(activate)activate();
}
