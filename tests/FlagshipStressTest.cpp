#include "../src/DecoderScheduler.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <random>
#include <set>
using namespace remedia;
struct Stress {
 std::vector<DecoderDemand> items;
 std::set<size_t> served;
 size_t starts=0,stops=0,maxLive=0,maxPixels=0;
 explicit Stress(const std::vector<size_t>& p):items(p.size()){for(size_t i=0;i<p.size();i++)items[i].pixels=p[i];}
 void step(double now,DecoderBudget b){
  auto p=planDecoders(items,now,b);
  for(auto i:p.stop){assert(items[i].running);items[i].running=false;stops++;}
  if(p.start<items.size()){
   auto& d=items[p.start];assert(d.visible&&!d.running&&now>=d.retryAt);
   d.running=true;d.activeSince=now;starts++;served.insert(p.start);
  }
  size_t n=0,px=0;
  for(auto& d:items)if(d.running){assert(d.visible);d.lastServed=now;n++;px+=d.pixels;}
  assert(n<=b.sessions&&px<=b.pixels);
  maxLive=std::max(maxLive,n);maxPixels=std::max(maxPixels,px);
 }
};
int main(int argc,char** argv){
 assert(argc==2);std::ifstream f(argv[1]);std::vector<size_t> pixels;size_t x;
 while(f>>x)pixels.push_back(x);
 assert(pixels.size()==56);
 // All actual 1x and 2x media entries made visible together, intentionally more
 // severe than any real scene. Exercise low- and high-capacity pools.
 for(size_t cap:{3u,8u,24u}){
  Stress s(pixels);for(auto& d:s.items)d.visible=true;
  DecoderBudget b{cap,8u*1024u*1024u,2.0};
  for(int frame=1;frame<=60*120;frame++)s.step(frame/60.0,b);
  assert(s.served.size()==pixels.size());
  printf("all-visible cap=%zu served=%zu/%zu peak=%zu peakPixels=%zu starts=%zu stops=%zu\n",cap,s.served.size(),pixels.size(),s.maxLive,s.maxPixels,s.starts,s.stops);
 }
 // Mixed visible sets and 1000 cached assets; pressure reduction, retry and
 // context-loss (all invisible) with deterministic scheduling over 18000 frames.
 std::vector<size_t> cache=pixels;
 while(cache.size()<1000)cache.push_back(256*256);
 Stress s(cache);std::mt19937 rng(20261229);
 for(int frame=1;frame<=18000;frame++){
  const double t=frame/60.0; if(frame%90==1){
   for(auto& d:s.items)d.visible=false;
   for(size_t i=0;i<18;i++)s.items[rng()%56].visible=true;
  }
  if(frame%79==0){auto i=rng()%56;if(!s.items[i].running)s.items[i].retryAt=t+1;}
  if(frame%301==0)for(auto& d:s.items)d.visible=false;
  DecoderBudget b{(frame%1200)<600?3u:24u,8u*1024u*1024u,2.0};
  s.step(t,b);
 }
 for(auto& d:s.items)d.visible=false;
 s.step(301,{24,8u*1024u*1024u,2.0});for(auto& d:s.items)assert(!d.running);
 printf("mixed 1000 cached, 18000 frames: served=%zu peak=%zu starts=%zu stops=%zu, final active=0\n",s.served.size(),s.maxLive,s.starts,s.stops);
}
