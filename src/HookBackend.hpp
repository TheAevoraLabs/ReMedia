#pragma once
#include <dlfcn.h>
#include <link.h>
#include <cstring>
#include <string>
namespace remedia {
// Borrow Kiwi's already loaded hook backend. Never load a second copy.
struct HookBackend {
 using Init=void(*)(bool);
 using Install=void*(*)(void*,void*,void**);
 using Remove=void(*)(void*);
 void* handle=nullptr;
 Init init=nullptr;
 Install install=nullptr;
 Remove remove=nullptr;
 static int findLoaded(dl_phdr_info* i,size_t,void* opaque) {
  const char* path=i->dlpi_name;
  if(!path||!*path)return 0;
  const char* leaf=strrchr(path,'/');
  if(strcmp(leaf?leaf+1:path,"libGlossHook.so"))return 0;
  auto* result=static_cast<std::string*>(opaque);
  *result=path;
  return 1;
 }
 bool open() {
  if(handle&&init&&install&&remove)return true;
  handle=dlopen("libGlossHook.so",RTLD_NOW|RTLD_NOLOAD);
  if(!handle){std::string path;dl_iterate_phdr(findLoaded,&path);if(!path.empty())handle=dlopen(path.c_str(),RTLD_NOW|RTLD_NOLOAD);}
  if(!handle)return false;
  init=reinterpret_cast<Init>(dlsym(handle,"GlossInit"));
  install=reinterpret_cast<Install>(dlsym(handle,"GlossHook"));
  remove=reinterpret_cast<Remove>(dlsym(handle,"GlossHookDelete"));
  if(!init||!install||!remove){close();return false;}
  // GlossHook documents this as idempotent and required if a client uses
  // hooks from a constructor. Do not request linker interception.
  init(false);
  return true;
 }
 void close() {
  if(handle)dlclose(handle);
  handle=nullptr;init=nullptr;install=nullptr;remove=nullptr;
 }
};
}
