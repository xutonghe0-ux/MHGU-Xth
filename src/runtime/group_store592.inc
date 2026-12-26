// Group switches gate the saved member preferences. The game's existing
// order and cheat files still contain only the effective enable flags.
struct Member592 { std::string key; bool on; };
struct Group592 {
    bool mod=true, enabled=true;
    std::string name;
    std::vector<Member592> members;
};
using Groups592=std::vector<Group592>;
Groups592 groups592,saved592;
Group592 pick592;
int current592=-1;
bool naming592=false, accepted592=false;
std::vector<std::string> codes592;
std::map<std::string,int> index592;
std::string path592(){
    char path[1100]; config_path(path,sizeof path);
    return std::string(path)+".groups";
}
std::string encode592(const Groups592 &groups){
    std::ostringstream out;
    out<<"Xth1\n";
    for(const auto &g:groups){
        out<<g.mod<<" "<<g.enabled<<" "<<std::quoted(g.name)<<" "<<g.members.size()<<"\n";
        for(const auto &m:g.members)out<<m.on<<" "<<std::quoted(m.key)<<"\n";
    }
    return out.str();
}
bool decode592(std::istream &in,Groups592 &result){
    std::string tag;
    if(!(in>>tag) || tag!="Xth1")return false;
    Groups592 list;
    while((in>>std::ws).peek()!=EOF){
        Group592 g;size_t count;
        if(!(in>>g.mod>>g.enabled>>std::quoted(g.name)>>count) || count>100000)return false;
        for(size_t i=0;i<count;++i){
            Member592 m;
            if(!(in>>m.on>>std::quoted(m.key)))return false;
            g.members.push_back(m);
        }
        list.push_back(std::move(g));
    }
    result=std::move(list);return true;
}
bool persist592(){
    std::string path=path592(), tmp=path+".tmp";
    std::ofstream file(tmp,std::ios::trunc);
    file<<encode592(groups592);file.close();
    if(!file || std::rename(tmp.c_str(),path.c_str())!=0)return false;
    saved592=groups592;return true;
}
int locate592(bool mod,const std::string &key){
    if(mod)return mod_index(key);
    auto it=index592.find(key);return it==index592.end()?-1:it->second;
}
bool state592(bool mod,int i){return mod?mods.draft[i].on:cheat_tab.draft[i]!=0;}
void apply592(Group592 &g){
    for(auto &m:g.members){
        int i=locate592(g.mod,m.key);
        if(i<0)continue;
        if(g.mod)mods.draft[i].on=g.enabled && m.on;
        else if(!cheats_master(i))cheat_tab.draft[i]=g.enabled && m.on;
    }
}
void all592(bool mod,bool on){
    for(auto &g:groups592)if(g.mod==mod){
        g.enabled=on;
        if(on)for(auto &m:g.members)m.on=true;
    }
}
void sortMods592(Group592 &g){
    std::stable_sort(g.members.begin(),g.members.end(),[](const Member592&a,const Member592&b){
        return mod_index(a.key)<mod_index(b.key);
    });
}
void load592(){
    codes592.clear();index592.clear();naming592=accepted592=false;current592=-1;
    std::map<std::string,int> seen;
    for(int i=0;i<(int)cheat_tab.draft.size();++i){
        std::string base=std::string(cheats_file(i))+"\t"+cheats_name(i);
        auto key=base+"\t"+std::to_string(seen[base]++);
        codes592.push_back(key);index592[key]=i;
    }
    groups592.clear();std::ifstream file(path592());
    if(file)decode592(file,groups592);
    for(auto &g:groups592){
        for(auto &m:g.members){
            int i=locate592(g.mod,m.key);
            if(i>=0 && g.enabled)m.on=state592(g.mod,i);
        }
        if(g.mod)sortMods592(g);
        apply592(g);
    }
    saved592=groups592;
}
int member592(const Group592 &g,const std::string &key){
    for(int i=0;i<(int)g.members.size();++i)if(g.members[i].key==key)return i;
    return -1;
}
int owner592(bool mod,const std::string &key){
    for(int i=0;i<(int)groups592.size();++i)
        if(groups592[i].mod==mod && member592(groups592[i],key)>=0)return i;
    return -1;
}
void commit592(){
    for(auto &g:groups592)if(g.mod==pick592.mod){
        g.members.erase(std::remove_if(g.members.begin(),g.members.end(),[](const Member592 &m){
            return member592(pick592,m.key)>=0;
        }),g.members.end());
    }
    if(current592>=0){
        auto &old=groups592[current592];
        old.enabled=true;apply592(old);
        groups592.erase(groups592.begin()+current592);
    }
    if(!pick592.members.empty()){
        apply592(pick592);
        groups592.insert(current592<0?groups592.end():groups592.begin()+current592,pick592);
    }
    groups592.erase(std::remove_if(groups592.begin(),groups592.end(),[](const Group592 &g){return g.members.empty();}),groups592.end());
}
