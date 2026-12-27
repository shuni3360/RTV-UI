#include <cassert>
#include <functional>
#include <string>
#include <iostream>
#include "core-src/menu/tora_router.h"
#include "ui/browser.h"
#include "ui/navigation.h"
struct Item { std::string text,name,id;bool disabled;std::function<void(int)> callback; };
struct Def { std::vector<Item> items;int kind=1;std::string hudTitle;std::string title="Maps";float duration=10;std::function<void(int)> onExit; };
struct Fake final: IToraHud {
 unsigned live[64]{};
 int event=-1;
 bool ok=true;
 bool available() noexcept override{return ok;}
 int bad=-1;
 bool show(int s,unsigned t,int,const char*,const ToraRow* rows,int n,float,tora::Lang lang) noexcept override {
    assert(n==2 && rows[0].disabled && !rows[1].disabled);
    if(ok)live[s]=t;
    return ok;
 }
 bool search(int s,unsigned t,const char*) noexcept override{return live[s]==t;}
 void update(int,unsigned,const int*,int,float) noexcept override{}
 int poll(int s,unsigned t) noexcept override {assert(t && live[s]==t);return s==bad?-3:event;}
 void close(int s,unsigned t) noexcept override {assert(live[s]==t);live[s]=0;}
};
int main(){
 Fake ui;
 ToraRouter<Def> router;
 int picks=0,exit=0,fallback=0;
 Def d{{{"A","a","101",true,[](int){assert(false);}},{"B","b","102",false,[&](int s){assert(!router.active(s));++picks;}}}};
 d.onExit=[&](int){++exit;};
 auto tick=[&]{router.tick([&](int s,int kind){assert(!router.active(s)&&kind==1);++fallback;});};
 assert(!router.show(0,d));
 router.ui=&ui;
 assert(!router.show(-1,d)&&!router.show(64,d));
 ui.ok=false;assert(!router.show(0,d));ui.ok=true;
 for(int s=0;s<64;++s)assert(router.show(s,d));
 assert(router.search(0,"t3")&&!router.search(0,std::string(129,'x')));
 tick();ui.event=1;tick();tick();assert(picks==64);
 for(int i:{0,2,-2,-3}){ui.event=i;router.show(1,d);tick();}
 assert(exit==1&&picks==64&&fallback==1);
 router.show(2,d);router.ui=nullptr;tick();assert(fallback==2);
 router.ui=&ui;router.show(3,d);router.reset();assert(!router.active(3));
 d.kind=0;ui.event=1;ui.bad=1;
 assert(router.show(0,d)&&router.show(1,d));
 int cancelled=0;
 router.tick([&](int s,int kind){assert(s==1&&kind==0);++cancelled;router.reset();});
 assert(cancelled==1&&picks==64&&!router.active(0)&&!router.active(1));
 ui.bad=-1;ui.ok=false;
 assert(!router.available()&&!router.show(0,d));
 std::cout<<"PASS failure before click, renderer loss, no native fallback\n";
 rtv::Navigation nav;
 assert(!nav.update(0,3));nav.update(rtv::Down,3);assert(nav.selected==1);assert(nav.update(rtv::Use,3));assert(!nav.update(rtv::Use,3));
 std::vector<rtv::Map> maps{{"[T2] kz_a","kz_a","1"},{"[T2][G] kz_z","kz_z","2"},{"[T10] kz_c","kz_c","3"}};
 auto list=rtv::browserAll(maps,"","");
 assert(list.total==3&&list.rows.at(1).map==1&&list.counts.at(9)==1);
 assert(rtv::matches(maps[2],"10t kz_c")&&!rtv::matches(maps[2],"t1"));
 std::cout<<"PASS search length, T10 query,  64 slots, single dispatch, disabled/bounds, close, failure, unload, reset, W/S/E edge, Global-first, T10\n";
}
