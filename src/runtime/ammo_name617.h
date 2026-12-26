#pragma once
#include <string>
#include <cstdio>
static std::string ammo_name617(const char *name,unsigned count){
    std::string s=name?name:"弹药";
    if(s.rfind("LV",0)==0 || s.rfind("Lv",0)==0 || s.rfind("lv",0)==0)s.erase(0,2);
    for(const char *token:{" ","　","弹","發","发"}){
        size_t at;while((at=s.find(token))!=std::string::npos)s.erase(at,std::char_traits<char>::length(token));
    }
    size_t at;while((at=s.find("贯穿"))!=std::string::npos)s.replace(at,std::string("贯穿").size(),"贯通");
    return s+std::to_string(count);
}
