#include <cassert>
#include <iostream>
#include <unordered_set>
#include <unordered_map>
#include <algorithm>
#include <cstdint>
#define _INCLUDE_MMU_LOG_H_
int warnings=0;
#define MMU_LOG_WARN(...) (++warnings)
#define MMU_LOG_INFO(...) ((void)0)
namespace mmu {namespace log {void SetToFile(bool){} void SetRetentionDays(int){}}}
#include "core-src/config/config.cpp"
#include "utils/maplist.h"
#include "maplist/tora.h"
#include "ui/browser.h"
struct MapLister{
 static bool ParseLine(const std::string&,MapEntry&);
 static bool ReadFile(const char*,std::vector<MapEntry>&);
};
#include "reader.inc"
#include "fake.inc"
int main(int argc,char** argv){
 assert(argc==3);
 RTVConfig c;
 assert(RTV_LoadConfig(argv[1],c));
 assert(c.rtv.votePercentage==51 && c.mapvote.options==6 && c.mapvote.voteDuration==90 && c.mapvote.revoteEnabled && !c.mapvote.voteNotice && c.mapvote.runoffEnabled && !c.endOfMapVote.enabled && c.general.kzApiMaplist==0 && !c.general.mapValidationEnabled && c.general.displayKzTiers=="0" && c.extend.minutes==60 && c.nominate.max==1);
 std::cout<<"CFG PASS 51%, 6 options, 90s, revote/runoff, no end vote, file pool, tier columns off; warnings="<<warnings<<std::endl;
 for(auto file:{argv[2]}){
  std::vector<MapEntry> entries; assert(MapLister::ReadFile(file,entries));
  std::vector<rtv::Map> maps;
  std::set<std::string> ids,keys;
  int g=0, tagged=0;
  std::ifstream raw(file);std::string line;
  for(auto& e:entries){
   assert(std::getline(raw,line));if(line.back()=='\r')line.pop_back();
   assert(line==e.displayName+":"+e.workshopId);
   ids.insert(e.workshopId);keys.insert(e.mapName);
   g+=e.toraGlobal;tagged+=e.toraTagged;
   auto label=e.toraTagged?tora::label(e):e.displayName;
   maps.push_back({label,e.mapName,e.workshopId});
  }
  auto l=rtv::browserAll(maps,"","");
  std::cout<<"rows="<<entries.size()<<" ids="<<ids.size()<<" keys="<<keys.size()<<" tagged="<<tagged<<" global="<<g<<" unknown="<<l.counts.back()<<std::endl;
  if(!tagged)continue;
  assert(keys.size()==maps.size()&&ids.size()==maps.size()&&l.total==int(maps.size())&&tagged==l.total);
  bool local[11]={};
  for(auto row:l.rows)if(row.map>=0){if(rtv::hasGlobalFlag(maps[row.map]))assert(!local[row.group]);else local[row.group]=true;}
  if(file==argv[2]){
   BrowserUIBase<FakeHud> ui;
   ui.open(0,100,false,false,"",0,maps,"");
   double tm=1;
   auto click=[&](std::string key){return ui.click(0,key,++tm,maps,"");};
   click("expand_all");
   std::set<int> seen;
   while(true){
    auto snap=ui.sessions.at(0);
    for(size_t j=0;j<snap.rows.size();++j){
     int idx=snap.rows[j]; if(idx<0)continue;
     assert(seen.insert(idx).second);
     click("row_"+std::to_string(j));
     assert(ui.selectedByClick==idx && click("confirm"));
    }
    if(snap.page+1==snap.pages)break;
    assert(snap.rows.back()==rtv::BrowserNextPage);
    click("row_"+std::to_string(snap.rows.size()-1));
    assert(ui.sessions.at(0).page==snap.page+1);
   }
   assert(seen.size()==384);
   std::cout<<"Mock HUD PASS pages="<<ui.sessions.at(0).pages<<" confirmed="<<seen.size()<<std::endl;
   ui.closeAll();
   assert(maps.size()==384&&g==106&&l.counts.back()==1);
   int expected[]={35,79,75,53,50,52,31,8,0,0,1};
   for(int i=0;i<11;++i)assert(l.counts[i]==expected[i]);
   assert(rtv::browserAll(maps,"t1 kz_lean","").total==1);
   assert(rtv::browserAll(maps,"t3 sillycats V3","").total==1);
  }else assert(maps.size()==381&&g==96);
 }
}
