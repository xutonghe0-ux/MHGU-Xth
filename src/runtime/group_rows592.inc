void groupMain592(std::vector<Row> &r,bool mod){
    action(r,"new.group592",mod?"＋ MOD分组":"＋ 金手指分组",[mod](){
        naming592=true;current592=-1;pick592=Group592{};pick592.mod=mod;
        keyboard("输入分组名称","",96,[](const std::string &text,std::string &error){
            auto start=text.find_first_not_of(" \t\r\n");
            if(start==std::string::npos){error="请输入分组名称";return false;}
            auto name=text.substr(start,text.find_last_not_of(" \t\r\n")-start+1);
            for(auto &g:groups592)if(g.mod==pick592.mod && g.name==name){error="分组名称已存在";return false;}
            pick592.name=name;accepted592=true;return true;
        });
    });
    for(int i=0;i<(int)groups592.size();++i){
        auto &g=groups592[i];if(g.mod!=mod)continue;
        Row row;row.id="group592."+std::to_string(i);row.title="【"+g.name+"】  "+std::to_string(g.members.size())+" 项";
        row.cold=mod;row.toggle=g.enabled;row.value=tr(g.enabled?"On":"Off");
        row.adjust=[i](int d){auto &g=groups592[i];g.enabled=d>0;apply592(g);changed592=true;s.saved_notice=false;};
        row.toggle_action=[i](){auto &g=groups592[i];g.enabled=!g.enabled;apply592(g);changed592=true;s.saved_notice=false;};
        row.activate=[i](){current592=i;push(View::Group592,"group.edit");};
        r.push_back(std::move(row));
    }
}
void selectRows592(std::vector<Row> &r){
    bool mod=pick592.mod;
    int count=mod?(int)mods.draft.size():(int)codes592.size();
    for(int i=0;i<count;i++){
        std::string key=mod?std::string(mods.draft[i].name):codes592[i];
        int owner=owner592(mod,key);
        bool chosen=member592(pick592,key)>=0;
        Row row;row.id="pick."+std::to_string(i);
        row.title=mod?key:cheats_name(i);
        if(!mod)row.title+=" · "+std::string(cheats_file(i));
        if(owner>=0 && owner!=current592)row.title+="  [移自 "+groups592[owner].name+"]";
        row.toggle=chosen;row.value=chosen?"已选":"未选";
        row.activate=[mod,key,i,owner](){
            int at=member592(pick592,key);
            if(at>=0)pick592.members.erase(pick592.members.begin()+at);
            else{
                bool on=state592(mod,i);
                if(owner>=0){auto &g=groups592[owner];on=g.members[member592(g,key)].on;}
                pick592.members.push_back({key,on});
            }
            s.saved_notice=false;
        };
        row.toggle_action=row.activate;
        if(!mod && cheats_master(i))row.title+=" [始终开启]";
        r.push_back(std::move(row));
    }
    if(!count)action(r,"empty592","暂无可选项目",[](){},false);
}
void detailRows592(std::vector<Row> &r){
    auto &g=groups592[current592];
    action(r,"group.edit","编辑成员（清空并保存可解散分组）",[](){
        pick592=groups592[current592];push(View::Pick592,"pick.0");
    });
    for(bool on:{true,false})action(r,on?"g.on":"g.off",on?"组内一键全开":"组内一键全关",[on](){
        auto &g=groups592[current592];
        for(auto &m:g.members)m.on=on;
        apply592(g);changed592=true;s.saved_notice=false;
    });
    for(int k=0;k<(int)g.members.size();++k){
        auto &m=g.members[k];int i=locate592(g.mod,m.key);
        Row row;row.id="member."+std::to_string(k);
        row.title=g.mod?m.key:i<0?"已移除":std::string(cheats_name(i))+" · "+cheats_file(i);
        row.enabled=i>=0;row.toggle=m.on;row.value=tr(m.on?"On":"Off");row.cold=g.mod;row.menu=true;
        if(!g.mod && i>=0 && cheats_master(i)){row.enabled=false;row.value="始终开启";row.title+=" [主代码]";}
        row.toggle_action=[k](){
            auto &g=groups592[current592];g.members[k].on=!g.members[k].on;apply592(g);changed592=true;s.saved_notice=false;
        };
        Row copy=row;
        row.activate=[copy,k](){
            choices(copy,{copy.toggle?"关闭":"开启","上移","下移"},-1,[copy,k](int v){
                if(!v){copy.toggle_action();return;}
                auto &g=groups592[current592];int to=k+(v==1?-1:1);
                if(to<0 || to>=(int)g.members.size())return;
                if(g.mod){
                    int a=mod_index(g.members[k].key),b=mod_index(g.members[to].key);
                    if(a<0 || b<0)return;
                    std::swap(mods.draft[a],mods.draft[b]);
                }
                std::swap(g.members[k],g.members[to]);changed592=true;s.saved_notice=false;
                focus("member."+std::to_string(to));
            });
        };
        r.push_back(std::move(row));
    }
}
