#pragma once
#include "map_entry.h"
#include <ctime>
#include <fstream>
#include <cstdio>
namespace tora {
inline bool save(const std::string& path,const std::vector<MapEntry>& maps){
    if(maps.empty()) return false;
    std::ofstream f(path+".tmp");
    f<<"TORA1 "<<std::time(nullptr)<<" "<<maps.size()<<"\n";
    for(const auto& m:maps){
        if(m.workshopId.empty() || m.workshopId.find_first_not_of("0123456789")!=std::string::npos) return false;
        f<<m.workshopId;
        for(auto v:{&m.classicTiers,&m.vanillaTiers}){
            f<<" "<<v->size();
            for(int t:*v) f<<" "<<t;
        }
        f<<"\n";
    }
    f.close();
    return f && std::rename((path+".tmp").c_str(),path.c_str())==0;
}
inline std::vector<MapEntry> load(const std::string& path,long& age){
    std::ifstream f(path);
    std::string tag;
    long stamp;
    int n;
    if(!(f>>tag>>stamp>>n)||tag!="TORA1"||n<1||n>10000||stamp<=0||stamp>std::time(nullptr)) return {};
    age=std::time(nullptr)-stamp;
    std::vector<MapEntry> out(n);
    for(auto& m:out){
        if(!(f>>m.workshopId)||m.workshopId.find_first_not_of("0123456789")!=std::string::npos) return {};
        for(auto v:{&m.classicTiers,&m.vanillaTiers}){
            int count;
            if(!(f>>count)||count<0||count>256) return {};
            v->resize(count);
            for(int& t:*v) if(!(f>>t)||t<1||t>10) return {};
        }
    }
    return out;
}
}
