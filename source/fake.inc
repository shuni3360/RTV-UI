#include "browser_ui.h"
#include <cassert>
#include <iostream>
#include <tuple>

// Model persistent network state, not just the last render's writes.
struct FakeHud {
    using Key=std::tuple<int,std::string,std::string>;
    struct State {
        std::map<Key,std::string> text;
        std::map<Key,bool> classes;
        std::set<std::string> panels;
        bool capture=false;
    };
    inline static int next=0;
    inline static std::map<int,State> live;
    inline static bool failWrite=false;
    int id=0;
    explicit FakeHud(std::string p){assert(p=="panorama/layout/custom_game/rtv_ui/browser_v4.xml");}
    void init(ISchemaSystem*){}
    CEntityInstance* get(){return id?reinterpret_cast<CEntityInstance*>(static_cast<uintptr_t>(id)):nullptr;}
    void ensure(){if(!id){id=++next;live.emplace(id,State{});}}
    void destroy(){assert(id&&live.erase(id)==1);id=0;}
    void capture(int,bool enabled){live.at(id).capture=enabled;}
    void set(std::string p,std::string v,int slot){setVariable(p,"text",v,slot);}
    void setVariable(std::string p,std::string n,std::string v,int slot){
        if(failWrite)throw std::runtime_error("test write failure");
        auto& s=live.at(id);s.panels.insert(p);s.text[{slot,p,n}]=v;
    }
    void setClass(std::string p,std::string c,bool v,int slot){
        auto& s=live.at(id);s.panels.insert(p);s.classes[{slot,p,c}]=v;
    }
};

