#pragma once
#include "browser.h"
#include "ballot.h"
#include "personal_huds.h"
#include <cstdint>
class ISchemaSystem;
class CEntityInstance;

template<class HudType>
class BrowserUIBase {
    HudType prototype{"panorama/layout/custom_game/rtv_ui/browser_v4.xml"};
    rtv::PersonalHuds<HudType> huds;
    // Reuse only a small page of row IDs; old pages never grow network state.
    std::map<int,size_t> previousRows;
public:
    double timeout=120;
    int selectedByClick=-1;
    std::map<int,rtv::BrowserSession> sessions;
    void init(ISchemaSystem* schemas){prototype.init(schemas);}
    CEntityInstance* entity(int slot){
        if(slot<0||slot>=64||!huds.entries[slot])return nullptr;
        return huds.entries[slot]->hud.get();
    }
    bool visibleTo(int owner,int recipient,uint64_t steam)const{return huds.visibleTo(owner,recipient,steam);}
    void forget(){sessions.clear();previousRows.clear();huds.forget();}
    void close(int slot){
        if(slot<0||slot>=64)return;
        if(huds.entries[slot])huds.entries[slot]->hud.capture(slot,false);
        huds.close(slot);
        previousRows.erase(slot);
        sessions.erase(slot);
    }
    void closeAll(){while(!sessions.empty())close(sessions.begin()->first);}
    void destroy(){closeAll();huds.clear();previousRows.clear();}
    void render(int slot,const std::vector<rtv::Map>& maps,const std::string& current){
        auto found=sessions.find(slot);if(found==sessions.end())return;auto& s=found->second;
        auto& hud=huds.open(slot,s.steam,prototype);
        const auto list=rtv::browserAll(maps,s.query,current);
        std::vector<rtv::BrowserRow> expandedRows;
        for(const auto& row:list.rows)
            if(row.map<0||s.expanded.count(rtv::tiers[row.group]))expandedRows.push_back(row);
        s.pages=std::max(size_t{1},(expandedRows.size()+rtv::BrowserPageSize-1)/rtv::BrowserPageSize);
        s.page=std::min(s.page,s.pages-1);
        s.rows.clear();s.rowGroups.clear();s.visible.clear();
        auto add=[&](const rtv::BrowserRow& row){
            s.rows.push_back(row.map);s.rowGroups.push_back(row.group);
            if(row.map>=0)s.visible.insert(row.map);
        };
        if(s.page>0)add({rtv::BrowserPreviousPage,0});
        const size_t begin=s.page*rtv::BrowserPageSize;
        for(size_t row=begin;row<std::min(begin+rtv::BrowserPageSize,expandedRows.size());++row)add(expandedRows[row]);
        if(s.page+1<s.pages)add({rtv::BrowserNextPage,0});
        if(!s.visible.count(s.selected))s.selected=-1;
        auto text=[&](const std::string& p,const std::string& v){hud.set(p,v,slot);};
        auto cls=[&](const std::string& p,const std::string& c,bool v){hud.setClass(p,c,v,slot);};
        if(!s.canMap)s.mapMode=false;
        auto tr=[&](const char* en,const char* tw,const char* cn){return tora::pick(s.lang,en,tw,cn);};
        text("subtitle",tr("MAP BROWSER","地圖瀏覽","地图浏览"));
        text("nominate_label",tr("Nominate","預定","预定"));
        text("mode_map_label",tr("Change map","換圖","换图"));
        text("expand_label",tr("Expand all","全部展開","全部展开"));
        text("collapse_label",tr("Collapse all","全部收合","全部收起"));
        text("clear_label",tr("Clear","清除","清除"));
        text("empty_results",tr("No matching maps. Try another query or Clear.","找不到地圖，請更換關鍵字或清除搜尋。","找不到地图，请更换关键词或清除搜索。"));
        text("selected_label",tr("SELECTED MAP","已選地圖","已选地图"));
        text("footer",tr("Scroll to browse · X to close","捲動瀏覽 · X 關閉","滚动浏览 · X 关闭"));
        text("browser_title",s.mapMode?tr("Change map","換圖","换图"):tr("Nominate a map","預定地圖","预定地图"));
        text("action_text",s.mapMode?tr("Change map","換圖","换图"):tr("Nominate","預定","预定"));
        text("search_summary",std::to_string(list.total)+(s.query.empty()?" maps":" matches")+" \xC2\xB7 Page "+std::to_string(s.page+1)+"/"+std::to_string(s.pages)+(s.query.empty()?"":" \xC2\xB7 Search: "+s.query)); 
        if(s.lang!=tora::Lang::en){
            auto summary=std::to_string(list.total)+(s.query.empty()?tr(""," 張地圖"," 张地图"):tr(""," 筆結果"," 条结果"));
            summary+=" · 第 "+std::to_string(s.page+1)+"/"+std::to_string(s.pages)+tr(""," 頁"," 页");
            if(!s.query.empty())summary+=tr(""," · 搜尋："," · 搜索：")+s.query;
            text("search_summary",summary);
        }
        cls("mode_map","collapsed",!s.canMap);cls("mode_map_label","collapsed",!s.canMap);
        cls("mode_nominate","active",!s.mapMode);cls("mode_map","active",s.mapMode);
        cls("empty_results","collapsed",list.total!=0);
        const size_t count=std::max(previousRows[slot],s.rows.size());
        for(size_t row=0;row<count;++row){
            const auto id="row_"+std::to_string(row);
            const bool present=row<s.rows.size();
            const int index=present?s.rows[row]:-1;
            const bool header=present&&index==-1;
            const bool expanded=present&&s.expanded.count(rtv::tiers[s.rowGroups[row]]);
            cls(id,"collapsed",!present);
            cls(id,"tier",header);
            cls(id,"selected",index>=0&&index==s.selected);
            std::string label;
            if(header){
                const auto group=s.rowGroups[row];const auto& key=rtv::tiers[group];
                label=std::string(expanded?"[-] ":"[+] ")+"Tier "+(key=="unknown"?"?":key.substr(1))+" \xC2\xB7 "+std::to_string(list.counts[group])+(list.counts[group]==1?" map":" maps");
                if(s.lang!=tora::Lang::en)label=std::string(expanded?"[-] ":"[+] ")+"Tier "+(key=="unknown"?"?":key.substr(1))+" · "+std::to_string(list.counts[group])+tr(""," 張地圖"," 张地图");
            }else if(index==rtv::BrowserPreviousPage)label=tr("<< Previous page","<< 上一頁","<< 上一页");
            else if(index==rtv::BrowserNextPage)label=tr("Next page >>","下一頁 >>","下一页 >>");
            else if(index>=0)label=rtv::browserLabelKey(maps[index].label);
            // Keep the separate tier label empty for group and navigation rows.
            auto tag=index>=0?tora::splitLabel(label):"";
            tora::setTier(hud,"tier_"+std::to_string(row),tag,slot);

            text(id,label);
            hud.setVariable(id,"global",index>=0&&rtv::hasGlobalFlag(maps[index])?"GLOBAL":"",slot);
        }
        previousRows[slot]=count;
        auto selectedName=s.selected<0?tr("Select a map","選擇地圖","选择地图"):rtv::browserLabelKey(maps[s.selected].label);
        tora::splitLabel(selectedName);
        text("selected_name",selectedName);
        text("selected_detail",s.selected<0?tr("Choose a row, then confirm.","請選擇地圖後確認。","请选择地图后确认。"):"Workshop ID: "+maps[s.selected].workshop);
        cls("selected_global","global-visible",s.selected>=0&&rtv::hasGlobalFlag(maps[s.selected]));
        text("result",s.result);
        cls("result","collapsed",s.result.empty());
    }
    void open(int slot,uint64_t steam,bool canMap,bool mapMode,const std::string& query,double now,const std::vector<rtv::Map>& maps,const std::string& current,tora::Lang lang=tora::Lang::en){
        // Reject unauthorized map commands without opening or replacing a HUD.
        if(mapMode&&!canMap)return;
        if(slot<0||slot>=64||!steam)throw std::invalid_argument("invalid browser owner");
        if(sessions.count(slot)&&sessions.at(slot).steam!=steam)close(slot);
        rtv::BrowserSession s;s.lang=lang;s.steam=steam;s.canMap=canMap;s.mapMode=mapMode&&canMap;s.query=query;s.expires=now+timeout;
        s.expanded=rtv::firstExpandedTier(rtv::browserAll(maps,query,current));
        s.result.clear();
        sessions[slot]=std::move(s);
        try{
            render(slot,maps,current);
            auto& hud=huds.entries[slot]->hud;
            hud.setClass("browser","collapsed",false,slot);hud.capture(slot,true);
        }catch(...){close(slot);throw;}
    }
    bool click(int slot,const std::string& button,double now,const std::vector<rtv::Map>& maps,const std::string& current,bool* navigated=nullptr){
        if(navigated)*navigated=false;
        selectedByClick=-1;
        auto found=sessions.find(slot);if(found==sessions.end())return false;auto& s=found->second;
        if(button=="close"){close(slot);return false;}
        if(now<s.nextClick)return false;
        s.nextClick=now+0.1;s.expires=now+timeout;
        if(button=="confirm"){
            if(s.selected>=0&&static_cast<size_t>(s.selected)<maps.size()&&s.visible.count(s.selected)&&!rtv::isCurrent(maps[s.selected],current))return true;
            s.result=tora::pick(s.lang,"Select a map first.","請先選擇地圖。","请先选择地图。");
        }else if(button=="mode_nominate"||button=="mode_map"){
            if(button=="mode_map"&&!s.canMap)return false;
            s.mapMode=button=="mode_map";s.result.clear();
        }else if(button=="clear_search"){
            s.query.clear();s.selected=-1;s.page=0;s.expanded=rtv::firstExpandedTier(rtv::browserAll(maps,"",current));
        }else if(button=="expand_all"){s.expanded=std::set<std::string>(rtv::tiers.begin(),rtv::tiers.end());s.page=0;s.selected=-1;}
        else if(button=="collapse_all"){s.expanded.clear();s.page=0;s.selected=-1;}
        else if(button.rfind("row_",0)==0){
            const auto id=button.substr(4);
            if(id.empty()||id.size()>3||id.find_first_not_of("0123456789")!=std::string::npos)return false;
            const size_t row=static_cast<size_t>(std::stoi(id));
            if(row>=s.rows.size()||row>=rtv::BrowserRowCapacity)return false;
            const auto& key=rtv::tiers[s.rowGroups[row]];const int index=s.rows[row];
            if(index==rtv::BrowserPreviousPage){if(s.page==0)return false;--s.page;s.selected=-1;}
            else if(index==rtv::BrowserNextPage){if(s.page+1>=s.pages)return false;++s.page;s.selected=-1;}
            else if(index<0){if(s.expanded.count(key))s.expanded.erase(key);else s.expanded.insert(key);s.page=0;s.selected=-1;}
            else{
                if(static_cast<size_t>(index)>=maps.size()||!s.visible.count(index)||!s.expanded.count(key)||rtv::isCurrent(maps[index],current))return false;
                s.selected=index;s.result.clear();selectedByClick=index;
            }
        }else return false;
        render(slot,maps,current);
        if(navigated && button!="confirm")*navigated=true;
        return false;
    }
};
