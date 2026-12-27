#include "menu_bridge.h"
#include "embedded.h"
#include "game/cvarquery.h"
#include "utils/log.h"
#include "src/common.h"
#include "src/utils/print_utils.h"
#include "src/vote/map_vote.h"

RTVMenuBridge g_RTVMenus;

void RTVMenuBridge::Init(){
    router.clientLanguage=mmu::cvarquery::GetClientLanguage;
    Refresh();
}
void RTVMenuBridge::Refresh(){
    router.ui=RTVUI_Renderer();
    if(!router.ui){
        MMU_LOG_WARN("RTV UI renderer is missing or incompatible.\n");
        g_MapVoteManager.UiFailure(-1);
    }
}
void RTVMenuBridge::Shutdown(){
    router.reset();
    router.ui=nullptr;
}
bool RTVMenuBridge::Available() const {return router.available();}
MenuHandle RTVMenuBridge::ShowMenu(int slot,const RTVMenuDef& def){
    if(!mmu::ValidSlot(slot))return kInvalidMenuHandle;
    if(def.kind!=0 && g_MapVoteManager.IsVoteActive()){
        RTV_PrintToChatT(slot,"Finish the vote before opening the map browser.");
        return kInvalidMenuHandle;
    }
    auto t=router.show(slot,def);
    if(!t){
        MMU_LOG_WARN("RTV UI failed to open: slot=%d kind=%d. Check renderer, Workshop assets and player state.\n",slot,def.kind);
        RTV_PrintToChatT(slot,"RTV UI is temporarily unavailable.");
    }
    return t;
}
void RTVMenuBridge::Tick(){
    router.tick([](int s,int kind){
        MMU_LOG_WARN("RTV UI render or input failure: slot=%d kind=%d.\n",s,kind);
        if(kind==0)g_MapVoteManager.UiFailure(s);
        else RTV_PrintToChatT(s,"RTV UI is temporarily unavailable.");
    });
}
void RTVMenuBridge::CloseMenu(int slot,MenuHandle menu){
    if(menu && router.active(slot)==menu)router.clear(slot);
}
bool RTVMenuBridge::HasMenu(int slot){return router.active(slot)!=0;}
