#pragma once
#include <string>
#include <vector>
#include <map>
#include <cmath>
#include "browser.h"
#include "../menu/language.h"
namespace tora {
inline std::string clockText(int seconds,Lang lang=Lang::en){
    if(seconds<0) seconds=0;
    return pick(lang,"Time left: ","剩餘時間：","剩余时间：")+std::to_string(seconds/60)+":"+(seconds%60<10?"0":"")+std::to_string(seconds%60);
}
inline std::string voteText(int n,Lang lang=Lang::en){return std::to_string(n)+(lang!=Lang::en?" 票":n==1?" vote":" votes");}
inline std::string splitLabel(std::string& label){
    if(label.rfind("[T",0)!=0)return "";
    auto end=label.find(']');
    if(end==std::string::npos)return "";
    auto tag=label.substr(0,end+1);
    if(tag!="[T?]" && tag!="[T10]" && !(tag.size()==4 && tag[2]>='1' && tag[2]<='9'))return "";
    label.erase(0,end+1);
    if(!label.empty()&&label[0]==' ')label.erase(0,1);
    return tag;
}
template<class H> void setTier(H& hud,const std::string& id,const std::string& tag,int slot=-1){
    hud.set(id,tag,slot);
    hud.setClass(id,"collapsed",tag.empty(),slot);
    for(int i=1;i<=8;++i)hud.setClass(id,"tier-tag"+std::to_string(i),tag=="[T"+std::to_string(i)+"]",slot);
    hud.setClass(id,"tier-tag9",tag=="[T?]"||tag=="[T9]"||tag=="[T10]",slot);
}
template<class H> void ballot(H& hud,const std::vector<std::string>& choices,const std::vector<int>& counts,int selected,Lang lang=Lang::en){
    int page=selected/6,n=int(choices.size());
    for(int row=0;row<6;++row){
        int i=page*6+row;
        auto key=std::to_string(row+1);
        std::string name=i<n?choices[i]:"";
        auto tag=splitLabel(name);
        hud.set("number"+key,i<n?std::to_string(i+1)+". ":"");
        setTier(hud,"tier"+key,tag);
        hud.set("choice"+key+"Name",name);
        hud.set("choice"+key+"Count",i<n?voteText(counts.at(i),lang):"");
        hud.setClass("choice"+key,"collapsed",i>=n);
    }
    std::string hint=pick(lang,"W / S: select · E: vote","W / S：選擇 · E：投票","W / S：选择 · E：投票");
    if(n>6)hint+=pick(lang," · Page "," · 第 "," · 第 ")+std::to_string(page+1)+"/"+std::to_string((n+5)/6)+pick(lang,""," 頁"," 页");
    hud.set("hint",hint);
    hud.highlightGlobal(selected%6);
}
}
