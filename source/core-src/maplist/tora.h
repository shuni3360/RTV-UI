#pragma once
#include "map_entry.h"
#include <algorithm>
#include <utility>
namespace tora {
inline bool parse(MapEntry& e) {
    const auto& s=e.displayName;
    if (!e.isWorkshop) return true;
    if (s.rfind("[T",0)!=0) {
        auto pos=s.rfind(" (T");
        if(pos==std::string::npos || pos==0) return true;
        auto end=s.find(')',pos+3);
        if(end==std::string::npos) return true;
        auto level=s.substr(pos+3,end-pos-3);
        auto tail=s.substr(end+1);
        if(!tail.empty() && tail!=" [G]") return true;
        if(level!="?" && level!="10" && !(level.size()==1 && level[0]>='1' && level[0]<='9')) return true;
        e.toraTagged=true;
        e.toraLocal=level=="?"?0:std::atoi(level.c_str());
        e.toraGlobal=!tail.empty();
        return true;
    }
    auto end=s.find(']');
    if (end==std::string::npos) return false;
    auto tier=s.substr(2,end-2);
    if (tier!="?" && tier!="10" && !(tier.size()==1 && tier[0]>='1' && tier[0]<='9')) return false;
    auto pos=end+1;
    bool global=s.compare(pos,3,"[G]")==0;
    if (global) pos+=3;
    if (pos>=s.size() || s[pos]!=' ') return false;
    auto name=s.substr(pos+1);
    name=name.substr(0,name.find(' '));
    if(name.empty() || name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=std::string::npos) return false;
    e.mapName=name;
    e.toraLocal=tier=="?" ? 0 : std::atoi(tier.c_str());
    e.toraTagged=true;
    e.toraGlobal=global;
    return true;
}
inline int tier(const MapEntry& e) {
    if(!e.classicTiers.empty()) return e.classicTiers.front();
    if(!e.vanillaTiers.empty()) return e.vanillaTiers.front();
    return e.toraLocal;
}
inline auto order(const MapEntry& e) {
    int t=tier(e);
    return std::make_pair(t?t:11,!e.toraGlobal);
}
inline std::string label(const MapEntry& e) {
    int t=tier(e);
    auto title=e.displayName.rfind("[T",0)==0 ? e.displayName.substr(e.displayName.find(' ')+1)
                                             : e.displayName.substr(0,e.displayName.rfind(" (T"));
    return "[T"+(t?std::to_string(t):"?")+"]"+(e.toraGlobal?"[G] ":" ")+title + (e.mapName.find(' ')!=std::string::npos ? " ("+e.workshopId+")" : "");
}
}


