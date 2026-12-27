#include <ISmmPlugin.h>
#include <engine2/ivengineserver2.h>
#include <engine2/isource2server.h>
#include <icvar.h>
#include <tier0/convar.h>
#include <entity2/entitysystem.h>
#include <ehandle.h>
#include <engine2/igameeventsystem.h>
#include <networksystem/inetworkmessages.h>
#include "usermessages.pb.h"
#include "vote.h"
#include "navigation.h"
#include "ballot.h"
#include "hud.h"
#include "personal_huds.h"
#include "map_end.h"
#include <chrono>
#include <random>
#include <charconv>
#include <filesystem/ifilesystem.h>
#include "browser_ui.h"
using BrowserUI = BrowserUIBase<Hud>;
#include "native_commands.h"
#include <engine2/inetworkserverservice.h>
#include <engine2/networkgameserverbase.h>
#include <engine2/igameresourceservice.h>
#include <array>

extern ISmmAPI* g_SMAPI;
extern ISmmPlugin* g_PLAPI;
extern PluginId g_PLID;
static IVEngineServer2* engine;
static ISource2Server* server;
static ISource2GameClients* clients;
static ISource2GameEntities* gameEntities;
static ISchemaSystem* schemas;
static INetworkMessages* networkMessages;
static IGameEventSystem* gameEvents;
static IFileSystem* filesystem;
static INetworkServerService* networkServer;
static double now() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
#include "../menu/embedded.h"
struct View {
    tora::Lang lang=tora::Lang::en;
    unsigned token=0;
    uint64_t steam=0;
    int kind=0, result=-1;
    double until=0;
    int last=-1;
    std::vector<int> counts;
    std::vector<rtv::Map> maps;
    std::vector<int> indices;
    std::vector<std::string> choices;
    rtv::Navigation nav;
    CEntityHandle pawn;
};

class RTVHud : public IToraHud {
    KHook::Virtual<ISource2GameEntities, void, CCheckTransmitInfo**, int, CBitVec<16384>&, CBitVec<16384>&, const Entity2Networkable_t**, const uint16*, int> transmitHook{&ISource2GameEntities::CheckTransmit, this, nullptr, &RTVHud::transmit};
    KHook::Virtual<ISource2GameClients, void, CPlayerSlot, int, uint32, const void*> clickHook{&ISource2GameClients::ClientSvcUserMessage, this, &RTVHud::click, nullptr};
    Hud hudPrototype;
    rtv::PersonalHuds<Hud> voteHuds;
    BrowserUI browser;
    uint64_t authenticated(int slot) {
        if(slot<0||slot>=64)return 0;
        const auto* steam=engine->GetClientSteamID(CPlayerSlot(slot));
        return steam&&steam->BIndividualAccount()&&engine->IsClientFullyAuthenticated(CPlayerSlot(slot))?steam->ConvertToUint64():0;
    }
    bool browserAssets() {
        return filesystem->FileExists("panorama/layout/custom_game/rtv_ui/browser_v4.vxml_c","GAME") &&
               filesystem->FileExists("panorama/styles/custom_game/rtv_ui/browser_v4.vcss_c","GAME");
    }
    View views[64];
    bool ready=false;
    Field pawnHandle,movementServices,movementButtons;
    std::string currentMap;
    // Use the original CS2 UI events, addressed only to the interacting player.
    void menuSound(int slot,bool confirm) noexcept {
        if(slot<0 || slot>=64 || !networkMessages || !gameEvents)return;
        try {
            auto* type=networkMessages->FindNetworkMessagePartial("SendAudio");
            if(!type || type->m_MessageId!=UM_SendAudio || !type->m_pfnAllocateMessage)return;
            auto* raw=type->AllocateMessage();
            if(!raw)return;
            auto* message=raw->ToPB<CUserMessageSendAudio>();
            if(!message){delete raw;return;}
            message->set_soundname(confirm?"UIPanorama.round_report_odds_up":"UIPanorama.round_report_odds_none");
            const uint64 recipients=uint64(1)<<slot;
            gameEvents->PostEventAbstract(0,false,1,&recipients,type,message,0,BUF_RELIABLE);
            delete raw;
        } catch(...) { /* Audio must never interrupt menu navigation or voting. */ }
    }
public:
    bool available() noexcept override {
        return ready && filesystem && GameEntitySystem() && browserAssets() &&
            filesystem->FileExists("panorama/layout/custom_game/rtv_ui/vote_v4.vxml_c","GAME") &&
            filesystem->FileExists("panorama/styles/custom_game/rtv_ui/vote_v4.vcss_c","GAME");
    }
    void close(int slot,unsigned token) noexcept override {
        if(slot<0||slot>=64||views[slot].token!=token)return;
        views[slot]=View{};
        try {browser.close(slot);voteHuds.close(slot);} catch(...){ready=false;}
    }
    bool show(int slot,unsigned token,int kind,const char* title,const ToraRow* rows,int count,float seconds,tora::Lang lang) noexcept override {
        if(!available()||!token||count<1||!authenticated(slot))return false;
        close(slot,views[slot].token);
        auto& v=views[slot];
        v.token=token;v.steam=authenticated(slot);v.kind=kind;v.lang=lang;
        v.until=now()+(seconds>0?seconds:120);
        try {
            if(kind==1 || kind==2){
                if(!browserAssets()) {close(slot,token);return false;}
                for(int i=0;i<count;++i){
                    if(rows[i].disabled)continue;
                    if(!*rows[i].id){close(slot,token);return false;}
                    v.maps.push_back({rows[i].text,rows[i].name,rows[i].id});
                    v.indices.push_back(i);
                }
                if(v.maps.empty()){close(slot,token);return false;}
                browser.open(slot,v.steam,kind==2,kind==2,"",now(),v.maps,currentMap,lang);
            }else{
                if(!filesystem->FileExists("panorama/layout/custom_game/rtv_ui/vote_v4.vxml_c","GAME") || !filesystem->FileExists("panorama/styles/custom_game/rtv_ui/vote_v4.vcss_c","GAME")){
                    close(slot,token);return false;
                }
                auto& h=voteHuds.open(slot,v.steam,hudPrototype);
                h.set("title",kind==3?tora::pick(lang,"Vote result","投票結果","投票结果"):
                      !std::strcmp(title,"Runoff vote")?tora::pick(lang,title,"決選投票","决选投票"):
                      tora::pick(lang,title,"投票選擇下一張地圖","投票选择下一张地图"));
                if(kind==3){
                    h.set("status",title);h.set("hint","");
                    for(int i=1;i<=6;i++)h.setClass("choice"+std::to_string(i),"collapsed",true);
                    h.highlightGlobal(-1);
                }else{
                    for(int i=0;i<count;++i)v.choices.emplace_back(*rows[i].name?rtv::browserLabelKey(rows[i].name):rows[i].text);
                    v.counts.assign(count,0);
                    tora::ballot(h,v.choices,v.counts,0,v.lang);
                }
            }
            return true;
        }catch(...){close(slot,token);return false;}
    }
    bool search(int slot,unsigned token,const char* query) noexcept override {
        if(slot<0||slot>=64||!token||!query||std::strlen(query)>128)return false;
        auto& v=views[slot];
        if(v.token!=token||v.result!=-1||v.steam!=authenticated(slot)||!browser.sessions.count(slot))return false;
        try{
            auto& s=browser.sessions.at(slot);
            s.query=query;s.selected=-1;s.page=0;s.result.clear();
            s.expanded=rtv::firstExpandedTier(rtv::browserAll(v.maps,s.query,currentMap));
            v.until=now()+120;
            browser.render(slot,v.maps,currentMap);return true;
        }catch(...){v.result=-3;return false;}
    }
    void update(int slot,unsigned token,const int* votes,int n,float left) noexcept override {
        if(slot<0||slot>=64||!token||!votes||n<1)return;
        auto& v=views[slot];
        if(v.kind!=0||v.token!=token||v.steam!=authenticated(slot)||int(v.choices.size())!=n)return;
        try {
            auto& h=voteHuds.entries[slot];
            if(!h || !h->hud.get()){v.result=-3;return;}
            v.until=now()+std::max(0.0f,left);
            if(!std::equal(v.counts.begin(),v.counts.end(),votes)){
                v.counts.assign(votes,votes+n);
                tora::ballot(h->hud,v.choices,v.counts,v.nav.selected,v.lang);
            }
        }catch(...){v.result=-3;}
    }
    int poll(int slot,unsigned token) noexcept override {
        if(slot<0||slot>=64)return -2;
        auto& v=views[slot];
        if(!ready || !GameEntitySystem())return -3;
        if(!token||v.token!=token||v.steam!=authenticated(slot))return -2;
        if(v.result==-3)return -3;
        if(now()>=v.until && v.kind!=0)return -2;
        if(v.result!=-1)return v.result;
        try{
            if(v.kind==3)return -1;
            if(v.kind)return browser.entity(slot)?-1:-3;
            auto& h=voteHuds.entries[slot];
            if(!h||!h->hud.get())return -3;
            int left=int(std::ceil(v.until-now()));
            if(left!=v.last){h->hud.set("status",tora::clockText(left,v.lang));v.last=left;}
            auto* controller=GameEntitySystem()->GetEntityInstance(CEntityIndex(slot+1));
            if(!controller)return -3;
            auto handle=pawnHandle.value<CEntityHandle>(controller);
            auto* pawn=GameEntitySystem()->GetEntityInstance(handle);
            auto* move=pawn?movementServices.value<void*>(pawn):nullptr;
            if(!move)return -3;
            if(handle!=v.pawn){v.pawn=handle;v.nav.initialized=false;}
            auto bits=*reinterpret_cast<const uint64*>(static_cast<const char*>(movementButtons.at(move))+sizeof(void*));
            int old=v.nav.selected;
            if(v.nav.update(bits,v.choices.size()) && left>0){
                menuSound(slot,true);
                return v.nav.selected;
            }
            if(old!=v.nav.selected){
                tora::ballot(h->hud,v.choices,v.counts,v.nav.selected,v.lang);
                if(left>0)menuSound(slot,false);
            }
            return -1;
        }catch(...){return -3;}
    }
    void OnLevelInit(const char* map,const char*,const char*,const char*,bool,bool) {
        currentMap=map?map:""; browser.forget();voteHuds.forget();
        for(auto& v:views)v=View{};
    }
    void OnLevelShutdown() {for(int i=0;i<64;++i)close(i,views[i].token);}

    bool Load(PluginId id, ISmmAPI* ismm, char* error, size_t maxlen, bool late) {

        if (!KHook::__exported__khook) {
            snprintf(error, maxlen, "KHook interface unavailable; RTV UI 0.4 requires KHook Metamod (API 18)");
            return false;
        }
        GET_V_IFACE_CURRENT(GetEngineFactory, engine, IVEngineServer2, INTERFACEVERSION_VENGINESERVER);
        GET_V_IFACE_CURRENT(GetEngineFactory, g_pCVar, ICvar, CVAR_INTERFACE_VERSION);
        GET_V_IFACE_ANY(GetServerFactory, server, ISource2Server, INTERFACEVERSION_SERVERGAMEDLL);
        GET_V_IFACE_ANY(GetServerFactory, gameEntities, ISource2GameEntities, INTERFACEVERSION_SERVERGAMEENTS);
        GET_V_IFACE_ANY(GetServerFactory, clients, ISource2GameClients, INTERFACEVERSION_SERVERGAMECLIENTS);
        GET_V_IFACE_CURRENT(GetEngineFactory, schemas, ISchemaSystem, SCHEMASYSTEM_INTERFACE_VERSION);
        GET_V_IFACE_CURRENT(GetEngineFactory, networkMessages, INetworkMessages, NETWORKMESSAGES_INTERFACE_VERSION);
        GET_V_IFACE_CURRENT(GetEngineFactory, gameEvents, IGameEventSystem, GAMEEVENTSYSTEM_INTERFACE_VERSION);
        GET_V_IFACE_CURRENT(GetFileSystemFactory, filesystem, IFileSystem, FILESYSTEM_INTERFACE_VERSION);
        GET_V_IFACE_CURRENT(GetEngineFactory, networkServer, INetworkServerService, NETWORKSERVERSERVICE_INTERFACE_VERSION);
        GET_V_IFACE_CURRENT(GetEngineFactory, g_pGameResourceServiceServer, IGameResourceService, GAMERESOURCESERVICESERVER_INTERFACE_VERSION);
        try {
            hudPrototype.init(schemas);
            browser.init(schemas);
            pawnHandle = Field(schemas, "CBasePlayerController", "m_hPawn");
            movementServices = Field(schemas, "CBasePlayerPawn", "m_pMovementServices");
            movementButtons = Field(schemas, "CPlayer_MovementServices", "m_nButtons");
        } catch (const std::exception& e) { snprintf(error, maxlen, "%s", e.what()); return false; }
        if (auto* game = networkServer->GetIGameServer()) {
            const char* name = game->GetMapName(); currentMap = name ? name : "";
        }

        ready=true;
        transmitHook.Add(gameEntities);clickHook.Add(clients);return true;
    }
    bool Unload(char*,size_t) {
        ready=false;clickHook.Remove(clients);transmitHook.Remove(gameEntities);OnLevelShutdown();return true;
    }
    KHook::Return<void> transmit(ISource2GameEntities*, CCheckTransmitInfo** infos, int count, CBitVec<16384>&, CBitVec<16384>&,
                  const Entity2Networkable_t**, const uint16*, int) {
        for (int owner = 0; owner < 64; ++owner) {
            auto& entry = voteHuds.entries[owner];
            if (!entry) continue;
            auto* entity = entry->hud.get();
            if (!entity) continue;
            const auto ownerSteam = authenticated(owner);
            const auto index = entity->GetRefEHandle().GetEntryIndex();
            for (int i = 0; i < count; ++i) {
                if (!infos[i]) continue;
                const int slot = infos[i]->m_nPlayerSlot.Get();
                // Each entity is sent only to its owner, including while spectating.
                if (!voteHuds.visibleTo(owner, slot, ownerSteam)) {
                    auto* bits = infos[i]->m_pTransmitEntity;
                    if (bits) bits->Clear(index);
                }
            }
        }
        // Browser entities contain only one owner's bounded page, and must not
        // be replicated to other players (including late joiners/spectators).
        for (int owner = 0; owner < 64; ++owner) {
            auto* entity = browser.entity(owner);
            if (!entity) continue;
            const auto ownerSteam = authenticated(owner);
            const auto index = entity->GetRefEHandle().GetEntryIndex();
            for (int i = 0; i < count; ++i) {
                if (!infos[i]) continue;
                const int slot = infos[i]->m_nPlayerSlot.Get();
                if (!browser.visibleTo(owner, slot, ownerSteam)) {
                    auto* bits = infos[i]->m_pTransmitEntity;
                    if (bits) bits->Clear(index);
                }
            }
        }
        return {KHook::Action::Ignore};
    }
    KHook::Return<void> click(ISource2GameClients*, CPlayerSlot playerSlot,int type,uint32 size,const void* data) {
        if(!ready||!GameEntitySystem()||type!=390)return {KHook::Action::Ignore};
        uint32_t packed=0;std::string button;
        if(!rtv::parseClick(data,size,packed,button))return {KHook::Action::Ignore};
        auto* entity=browser.entity(playerSlot.Get());
        if(!entity||GameEntitySystem()->GetEntityInstance(CEntityHandle::FromPackedInt(packed))!=entity)return {KHook::Action::Ignore};
        int slot=playerSlot.Get();const auto steam=authenticated(slot);auto found=browser.sessions.find(slot);
        if(!steam||found==browser.sessions.end()||found->second.steam!=steam)return {KHook::Action::Supersede};

        auto& v=views[slot];
        if(v.result!=-1||button=="mode_map"||button=="mode_nominate")return {KHook::Action::Supersede};
        try {
            bool navigated=false;
            if(browser.click(slot,button,now(),v.maps,currentMap,&navigated)){
                v.result=v.indices.at(browser.sessions.at(slot).selected);
                menuSound(slot,true);
            }else if(!browser.sessions.count(slot))v.result=-2;
            else {
                v.until=now()+120;
                if(navigated)menuSound(slot,false);
            }
        } catch(...){v.result=-3;}
        return {KHook::Action::Supersede};
    }
};
static RTVHud renderer;
bool RTVUI_Load(PluginId id,ISmmAPI* api,char* error,size_t length,bool late){
    return renderer.Load(id,api,error,length,late);
}
void RTVUI_Unload(){renderer.Unload(nullptr,0);}
void RTVUI_Map(const char* map){renderer.OnLevelInit(map,"","","",false,false);}
void RTVUI_EndMap(){renderer.OnLevelShutdown();}
IToraHud* RTVUI_Renderer(){return &renderer;}
