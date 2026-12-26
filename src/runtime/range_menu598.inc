static std::string rangeValue598(int choice){
    if(choice==-1)return "自定义 PNG";
    if(!choice)return "默认青蓝";
    char text[10];snprintf(text,sizeof text,"#%06X",unsigned(choice-1));
    return text;
}
static void rangeEntry598(std::vector<Row> &r){
    action(r,"range598","超范围划动蓝圈样式",[](){
        touch_icons.selected=TOUCH_RANGE_ICON598;
        touch_icons.notice.clear();
        push(View::TouchIconEdit,"ti.default");
    });
    int choice=0;
    touch_icon_get(TOUCH_RANGE_ICON598,&choice,nullptr);
    r.back().value=rangeValue598(choice);
    r.back().help="为当前武器的 X、A、Y 蓝圈设置颜色或透明 PNG。仅改变超范围划动时的边界提示，不改变触发距离、内外圈动作或半弧圈。返回自定义触控页面后保存布局。";
}
static bool parseColor598(const std::string &text,int &choice){
    size_t i=!text.empty() && text[0]=='#'?1:0;
    if(text.size()!=i+6)return false;
    int value=0;
    for(;i<text.size();i++){
        char c=text[i];
        int digit=c>='0' && c<='9'?c-'0':c>='a' && c<='f'?c-'a'+10:c>='A' && c<='F'?c-'A'+10:-1;
        if(digit<0)return false;
        value=value*16+digit;
    }
    choice=value+1;
    return true;
}
static void rangeColors598(std::vector<Row> &r,int choice){
    action(r,"range.rgb","自定义颜色（RGB）",[choice](){
        uint64_t generation=touch_layout_generation();
        keyboard("输入六位颜色值，例如 FF8800",choice>0?rangeValue598(choice).substr(1):"56E0FF",7,
            [generation](const std::string &text,std::string &error){
                int mode=0;
                if(!parseColor598(text,mode)){error="请填写六位十六进制颜色值，例如 FF8800。";return false;}
                if(!touch_icon_set(TOUCH_RANGE_ICON598,mode,nullptr,generation)){
                    error="布局已切换或写入失败，已保留原样式。";return false;
                }
                touch_icons.notice="蓝圈颜色已更新 · "+rangeValue598(mode);
                return true;
            });
        s.keyboard.select_all=true;
    });
    r.back().value=rangeValue598(choice);
    r.back().help="输入六位十六进制色值，依次表示红、绿、蓝。FF8800 为橙色，00FF00 为绿色。确认后替换当前圈图，恢复渐变圆环。";
    static const struct { const char *name;int rgb; } colors[]={
        {"深蓝",0x388aff},{"青绿",0x16ebbb},{"翠绿",0x62ed52},{"金黄",0xffda40},
        {"橙色",0xff8822},{"朱红",0xff4646},{"粉色",0xff87cb},{"紫色",0xb38aff},{"白色",0xffffff}};
    for(auto color:colors){
        int mode=color.rgb+1;
        action(r,"range."+std::to_string(mode),color.name,[mode](){set_touch_icon_choice(mode);});
        r.back().current=choice==mode;
        r.back().value=rangeValue598(mode);
        r.back().swatch598=IM_COL32((color.rgb>>16)&255,(color.rgb>>8)&255,color.rgb&255,255);
        r.back().help=std::string("将 X、A、Y 的提示圈改为")+color.name+"渐变圆环。选择颜色会停用自定义图片，触发半径不变。";
    }
}
