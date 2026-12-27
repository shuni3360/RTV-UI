#include "ui/ballot.h"
#include "core-src/vote/result_text.h"
#include "ui/navigation.h"
#include <map>
#include <cassert>
#include <iostream>
struct HUD{
 std::map<std::string,std::string> rows;
 int sel=-1;
 std::map<std::string,bool> classes;
 void setClass(std::string id,std::string cls,bool value,int=-1){classes[id+cls]=value;}
 void set(std::string id,std::string value,int=-1){rows[id]=value;}
 void highlightGlobal(int s){sel=s;}
};
int main(){
 assert(tora::language("tchinese")==tora::Lang::tw && tora::language("schinese")==tora::Lang::cn);
 assert(tora::language(nullptr)==tora::Lang::en && tora::language("japanese")==tora::Lang::en);
 assert(tora::clockText(24,tora::Lang::tw)=="剩餘時間：0:24");
 assert(tora::voteText(1,tora::Lang::cn)=="1 票");
 std::cout<<"PASS zh-Hant, zh-Hans and English fallback\n";
 assert(tora::clockText(90)=="Time left: 1:30" && tora::clockText(4)=="Time left: 0:04");
 assert(tora::voteText(1)=="1 vote" && tora::voteText(0)=="0 votes");
 assert(tora::extended(30,1)=="Map extended by 30 minutes \xC2\xB7 1 vote");
 assert(tora::result("Winner: kz_lean",3)=="Winner: kz_lean \xC2\xB7 3 votes");
 HUD split; tora::ballot(split,{"[T8] kz_cryomania","Extend Map (+60 min)"},{1,0},0);
 assert(split.rows["tier1"]=="[T8]" && split.rows["choice1Name"]=="kz_cryomania" && split.rows["tier2"].empty());
 assert(split.classes["tier1tier-tag8"] && split.classes["tier2collapsed"]);
 for(int i=1;i<=8;i++){
    tora::ballot(split,{"[T"+std::to_string(i)+"] map"},{1},0);
    for(int j=1;j<=8;j++)assert(split.classes["tier1tier-tag"+std::to_string(j)]==(i==j));
 }
 tora::ballot(split,{"[T?] map"},{0},0);
 assert(split.classes["tier1tier-tag9"]&&!split.classes["tier1tier-tag8"]);
 assert(split.rows["choice1Count"]=="0 votes"&&split.classes["choice2collapsed"]);
 std::cout<<"PASS T1-T8 and unknown reset, hidden empty rows\n";
 std::cout<<"PASS clock, singular, extension, winner, tagged and non-map options\n";
 for(int n=1;n<=64;++n){
  HUD h;rtv::Navigation nav;
  std::vector<std::string> names(n,"Map");std::vector<int> counts(n,0);
  nav.update(0,n);
  for(int i=0;i<n;++i){
   assert(nav.selected==i);counts[i]=i+3;
   tora::ballot(h,names,counts,nav.selected);
   assert(h.sel==i%6 && h.rows.at("choice"+std::to_string(h.sel+1)+"Name")=="Map" && h.rows.at("choice"+std::to_string(h.sel+1)+"Count")==tora::voteText(i+3));
   for(int j=n-(i/6)*6;j<6;j++)assert(h.rows.at("choice"+std::to_string(j+1)+"Name").empty());
   assert(nav.update(rtv::Use,n));assert(nav.selected==i);nav.update(0,n);nav.update(rtv::Down,n);nav.update(0,n);
  }
  assert(nav.selected==0);nav.update(rtv::Up,n);assert(nav.selected==n-1);
 }
 std::cout<<"PASS 1..64 options, 2080 picks, tally display, stale row clearing, wrap and global index\n";
}
