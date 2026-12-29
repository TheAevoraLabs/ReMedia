#include "../src/DecoderScheduler.hpp"
#include <cassert>
#include <cstdio>
#include <set>
using namespace remedia;
struct Model {
 std::vector<DecoderDemand> items; std::set<size_t> served;
 explicit Model(size_t n):items(n){for(auto& d:items)d.pixels=256*256;}
 void step(double t,DecoderBudget b={}){
  auto p=planDecoders(items,t,b);
  for(auto i:p.stop){assert(items[i].running);items[i].running=false;}
  if(p.start<items.size()){auto& d=items[p.start];assert(d.visible&&!d.running&&t>=d.retryAt);d.running=true;d.activeSince=t;served.insert(p.start);}
  size_t count=0,pixels=0;
  for(auto& d:items)if(d.running){assert(d.visible);d.lastServed=t;++count;pixels+=d.pixels;}
  assert(count<=b.sessions&&pixels<=b.pixels);
 }
 size_t active(){return std::count_if(items.begin(),items.end(),[](auto& d){return d.running;});}
};
int main(){
 // Caver retains 100 resources; menu draws only two, no registration cap.
 Model m(100);
 m.items[0].visible=m.items[1].visible=true;
 for(int f=1;f<5;++f)m.step(f/60.0);
 assert(m.active()==2);
 // Travel to a scene with twelve simultaneously visible videos (> old cap).
 m.items[0].visible=m.items[1].visible=false;
 for(int i=2;i<14;++i)m.items[i].visible=true;
 for(int f=5;f<30;++f)m.step(f/60.0);
 assert(m.active()==12&&!m.items[0].running&&!m.items[1].running);
 // Every visited root can go dormant; reentry restarts the cached texture.
 for(auto& d:m.items)d.visible=false;
 m.step(1);assert(m.active()==0);
 m.items[0].visible=m.items[1].visible=true;
 m.step(1.1);m.step(1.12);assert(m.active()==2);
 // Device capacity of 3 active sessions with 10 visible roots: lease fairly.
 Model pressure(10);DecoderBudget b{3,3*256u*256u,2.0};
 for(auto& d:pressure.items)d.visible=true;
 for(int f=1;f<1800;++f)pressure.step(f/60.,b);
 assert(pressure.active()==3&&pressure.served.size()==10);
 // Resource failure cooldown does not starve other roots; retry recovers.
 Model retry(3);retry.items[0].visible=retry.items[1].visible=retry.items[2].visible=true;
 retry.items[0].retryAt=3;
 retry.step(1);retry.step(2);assert(retry.active()==2&&!retry.items[0].running);
 retry.step(3);assert(retry.active()==3);
 // Pixel budget is independent of session count.
 Model huge(2);huge.items[0].pixels=huge.items[1].pixels=100;
 for(auto& d:huge.items)d.visible=true;
 huge.step(1,{24,100,2});huge.step(2,{24,100,2});assert(huge.active()==1);
 // Context loss represented as no visible roots must retire all sessions.
 for(auto& d:retry.items){d.visible=false;}
 retry.step(4);assert(!retry.active());
 puts("PASS: 100 cached assets; 12 concurrent; scene retirement/reentry; 10/10 capacity rotation; retry; pixel budget; context loss");
}
