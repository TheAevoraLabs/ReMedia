#include <cstdlib>
static bool ready=false;
static int initCount=0, installCount=0, removeCount=0;
extern "C" void GlossInit(bool linker) {if(linker)abort();ready=true;++initCount;}
extern "C" void* GlossHook(void* t,void*,void** o) {if(!ready)abort();++installCount;*o=t;return t;}
#ifndef OMIT_REMOVE
extern "C" void GlossHookDelete(void*) {if(!ready)abort();++removeCount;}
#endif
extern "C" int Count(int n){return n==0?initCount:n==1?installCount:removeCount;}
