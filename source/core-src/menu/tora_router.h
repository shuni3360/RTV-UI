#pragma once
#include "tora_api.h"
#include <array>
#include <string>
#include <vector>
#include <utility>
template<class Def> class ToraRouter {
    struct Session { unsigned token=0; Def def; };
    std::array<Session,64> sessions{};
    unsigned sequence=0;
public:
    bool available() const {return ui&&ui->available();}
    const char* (*clientLanguage)(int)=nullptr;
    tora::Lang language(int slot) const {return tora::language(clientLanguage?clientLanguage(slot):nullptr);}
    IToraHud* ui=nullptr;
    unsigned active(int s) const {return s>=0 && s<64?sessions[s].token:0;}
    void clear(int s){
        auto t=active(s);
        if(!t)return;
        sessions[s]=Session{};
        if(ui)ui->close(s,t);
    }
    bool search(int s,const std::string& query){
        auto t=active(s);
        return t && available() && query.size()<=128 && (sessions[s].def.kind==1 || sessions[s].def.kind==2)
            && ui->search(s,t,query.c_str());
    }
    void reset(){for(int s=0;s<64;++s)clear(s);}
    unsigned show(int s,const Def& d){
        if(s<0||s>=64)return 0;
        clear(s);
        if(!available()||d.items.empty())return 0;
        std::vector<ToraRow> rows;
        for(auto& i:d.items)rows.push_back({i.text.c_str(),i.name.c_str(),i.id.c_str(),i.disabled});
        unsigned t=0x80000000u|(++sequence&0x7fffffffu);
        if(!ui->show(s,t,d.kind,(d.hudTitle.empty()?d.title:d.hudTitle).c_str(),rows.data(),int(rows.size()),d.duration,language(s)))return 0;
        sessions[s]={t,d};
        return t;
    }
    // Detect failures for all players before dispatching any pending clicks.
    template<class F> void tick(F failed){
        std::array<int,64> events{};
        std::array<unsigned,64> tokens{};
        for(int s=0;s<64;++s){
            auto t=active(s);
            if(!t)continue;
            tokens[s]=t;
            int i=ui?ui->poll(s,t):-3;
            events[s]=i;
            if(i==-3){
                int kind=sessions[s].def.kind;
                clear(s);
                if(kind!=3)failed(s,kind);
            }
        }
        for(int s=0;s<64;++s){
            if(!tokens[s]||active(s)!=tokens[s]||events[s]==-1)continue;
            int i=events[s];
            auto d=std::move(sessions[s].def);
            clear(s);
            if(i==-2){if(d.onExit)d.onExit(s);}
            else if(i>=0 && size_t(i)<d.items.size() && !d.items[i].disabled && d.items[i].callback)d.items[i].callback(s);
        }
    }
};
