#include "../src/HookBackend.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
int main(int argc,char** argv) {
 remedia::HookBackend b;
 assert(!b.open()); // does not load even if file exists
 assert(argc==3);
 void* provider=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
 assert(provider);
 auto count=reinterpret_cast<int(*)(int)>(dlsym(provider,"Count"));
 assert(count&&count(0)==0);
 bool complete=argv[2][0]=='1';
 assert(b.open()==complete);
 if(!complete){assert(count(0)==0);assert(!b.handle);dlclose(provider);return 0;}
 assert(count(0)==1);assert(b.open()&&count(0)==1);
 int fake=1;void* orig=nullptr;
 auto token=b.install(&fake,&fake,&orig);assert(token&&orig==&fake&&count(1)==1);
 b.remove(token);assert(count(2)==1);
 b.close();assert(!b.handle);assert(count(0)==1);
 dlclose(provider);
 puts("Shared hook initialization and lifecycle PASS");
}
