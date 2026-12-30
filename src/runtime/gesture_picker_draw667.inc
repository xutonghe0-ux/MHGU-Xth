static void drawGesturePicker667(std::vector<Row>& rows,float width) {
    const float fontSize=ImGui::GetFontSize();
    const float gap=fontSize*.55f;
    const float toolbar=fontSize*2.05f;
    const float confirmWidth=toolbar*2.35f;
    const float columnWidth=(width-2*gap)/3;
    const float columnHeight=std::max(fontSize*3,ImGui::GetContentRegionAvail().y-toolbar-2*gap);
    const ImVec2 start=ImGui::GetCursorScreenPos();
    std::function<void()> activate;
    auto button=[&](const Row &row,ImVec2 size) {
        ImGui::PushID(row.id.c_str());
        ImGui::BeginDisabled(!row.enabled);
        const bool focused=s.focus==row.id && row.enabled;
        if (row.current || focused)
            ImGui::PushStyleColor(ImGuiCol_Button,vec(theme().row_focus));
        const ImGuiID id=ImGui::GetID("###choice");
        const bool help=row.id=="gesture.pick.help";
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,help?size.y*.5f:gap*.55f);
        const bool hit=ImGui::Button("###choice",size);
        ImGui::PopStyleVar();
        if (row.current || focused) ImGui::PopStyleColor();
        const ImRect rect(ImGui::GetItemRectMin(),ImGui::GetItemRectMax());
        auto *font=ImGui::GetFont();
        float sizeText=fontSize*1.30f;
        const float natural=font->CalcTextSizeA(sizeText,FLT_MAX,0,row.title.c_str()).x;
        if (natural>size.x-gap) sizeText*=std::max(1.f,size.x-gap)/natural;
        const auto extent=font->CalcTextSizeA(sizeText,FLT_MAX,0,row.title.c_str());
        ImGui::GetWindowDrawList()->AddText(font,sizeText,
            {rect.GetCenter().x-extent.x*.5f,rect.GetCenter().y-extent.y*.5f},
            ImGui::GetColorU32(ImGuiCol_Text),row.title.c_str());
        if (focused && touch_ui()) own_focus(ImGui::GetCurrentWindow(),id,rect);
        if (ImGui::IsItemHovered()) { s.hovered=row.id; s.pointing=true; }
        s.targets.push_back({row.id,rect.GetCenter(),row.enabled});
        ImGui::EndDisabled();
        ImGui::PopID();
        if (hit && !s.swallow) { focus(row.id); activate=row.activate; }
    };
    const float buttonsX=start.x+(width-toolbar-gap-confirmWidth)*.5f;
    ImGui::SetCursorScreenPos({buttonsX,start.y});
    button(rows.front(),{toolbar,toolbar});
    ImGui::SetCursorScreenPos({buttonsX+toolbar+gap,start.y});
    if (!s.gestureHelpOpen) {
        button(rows.back(),{confirmWidth,toolbar});
    } else {
        Row confirm;
        confirm.id="gesture.pick.apply";
        confirm.title="确定";
        confirm.enabled=false;
        button(confirm,{confirmWidth,toolbar});
    }
    const float top=start.y+toolbar+gap;
    static const char *const titles[]={"操作方式","按键","触发方式"};
    for (int column=0;column<3;++column) {
        ImGui::PushID(column);
        ImGui::SetCursorScreenPos({start.x+column*(columnWidth+gap),top});
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,gap);
        ImGui::PushStyleColor(ImGuiCol_ChildBg,ImVec4(.09f,.12f,.16f,1));
        const auto childFlags=ImGuiChildFlags_Borders|ImGuiChildFlags_AlwaysUseWindowPadding;
        if (ImGui::BeginChild("gesture-column",{columnWidth,columnHeight},childFlags)) {
            const auto heading=ImGui::GetCursorScreenPos();
            const float headingWidth=ImGui::GetContentRegionAvail().x;
            auto *font=ImGui::GetFont();
            const float headingSize=fontSize*1.45f;
            const auto titleSize=font->CalcTextSizeA(headingSize,FLT_MAX,0,titles[column]);
            ImGui::Dummy({headingWidth,headingSize*1.35f});
            ImGui::GetWindowDrawList()->AddText(font,headingSize,
                {heading.x+(headingWidth-titleSize.x)*.5f,heading.y+headingSize*.12f},
                theme().accent,titles[column]);
            ImGui::Separator();
            if (!s.gestureHelpOpen) {
                for (const auto &row:rows) {
                    if (row.wide!=column+1) continue;
                    button(row,{ImGui::GetContentRegionAvail().x,fontSize*2.05f});
                }
                if (touch_ui()) finger_scroll(ImGui::GetCurrentWindow());
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
        ImGui::PopID();
    }
    if (s.gestureHelpOpen) {
        auto *draw=ImGui::GetForegroundDrawList();
        draw->PushClipRect(start,{start.x+width,top+columnHeight},true);
        static const char *const details[]={
            "长按：划出范围后不松手为该按键长按",
            "连续划动：左右往返，每次换向触发一次。音量键每按一次触发一次。",
            "持续按：触发后就一直按住该按键，再次触发为关闭/松手",
            "连发：触发时不松手则20ms间隔重复按",
            "左摇杆方向：划动方向等于左摇杆方向",
            "立即：圈内设置在划出原按键时触发。圈外设置在越过蓝圈边缘时立即触发。圈外设为立即或勇气纳刀输入时，圈内动作留到松手确认。",
            "松手后：超出范围后松手才触发，优点可使用圈外按键，缺点触发有延迟。",
            "勇气纳刀输入：划动先按 Y，纳刀可接招后松开 Y 再出键。支持蓝圈内和蓝圈外，方向版同时输入划动方向。",
            "立即后长按：划出按键范围时立即结算原按键，随后按住设定按键直到松开。",
            "按住+松手：按住原键滑出范围，松手时保持原键按下并同时按下设定键。",
            "预输入左摇杆方向：记住划动方向，窗口开放时同时输入方向和按键。",
            "预输入：只出按键，不附加摇杆方向。等待动作窗口开放。同一指令在同一个动作窗口只出键一次。"
        };
        auto *font=ImGui::GetFont();
        const float panelWidth=width*.78f, padding=2*gap, wrap=panelWidth-2*padding;
        float size=fontSize, height=0;
        for (int fit=0;fit<24;++fit) {
            height=2*padding;
            for (const char *line:details) height+=font->CalcTextSizeA(size,FLT_MAX,wrap,line).y+size*.3f;
            if (height<=columnHeight) break;
            size*=.9f;
        }
        const ImVec2 min(start.x+(width-panelWidth)*.5f,top+(columnHeight-height)*.5f);
        const ImVec2 max(min.x+panelWidth,min.y+height);
        draw->AddRectFilled(min,max,IM_COL32(25,28,35,255),gap);
        draw->AddRect(min,max,theme().accent,gap);
        float y=min.y+padding;
        for (const char *line:details) {
            draw->AddText(font,size,{min.x+padding,y},IM_COL32(255,247,222,255),line,nullptr,wrap);
            y+=font->CalcTextSizeA(size,FLT_MAX,wrap,line).y+size*.3f;
        }
        draw->PopClipRect();
    }
    if (activate && !s.swallow) activate();
}
