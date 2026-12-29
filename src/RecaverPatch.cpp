// ReCaver compatibility patch, separate from the stock Caver GlossHook path.
// The existing AndroidVideoDecoder objects, factory and VideoManager remain
// engine-owned. No foreign shared_ptr, vtable or allocator crosses the ABI.
#undef REMEDIA_STOCK_ARMV7
#include "../sdk/recaver/caver/render/Texture.h"
#include "../sdk/recaver/caver/render/video/AndroidVideoDecoder.h"
#include "RecaverPatch.hpp"
#include "VersionGate.hpp"
#include "DecoderScheduler.hpp"
#include "Gif.hpp"
#include "Png.hpp"
#include "Video.hpp"
#include <dlfcn.h>
#include <android/log.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cerrno>
#include <cstdio>
#include <memory>
#include <mutex>
#include <map>
#include <vector>
#include <cstring>
#include <cmath>
namespace Caver { class RenderingContext; }
namespace remedia {
using namespace Caver;
#define LOG(...) __android_log_print(ANDROID_LOG_INFO,"ReMedia",__VA_ARGS__)
#define WARN(...) __android_log_print(ANDROID_LOG_WARN,"ReMedia",__VA_ARGS__)
using AD=AndroidVideoDecoder;
using RC=RenderingContext;
using VM=VideoManager;
static bool suffix(const std::string& p,const char* e){
 const size_t n=strlen(e);if(p.size()<n)return false;
 for(size_t i=0;i<n;++i){char c=p[p.size()-n+i];if(c>='A'&&c<='Z')c+=32;if(c!=e[i])return false;}return true;
}
struct Host {
 void* (*hook)(void*,void*,void**)=nullptr;
 bool (*unhook)(void*)=nullptr;
 bool (*open)(AD*,Texture*,const std::string&,float)=nullptr;
 void (*close)(AD*)=nullptr;
 void (*update)(AD*,float)=nullptr;
 void (*updateAll)(VM*,float)=nullptr;
 void (*bind)(RC*,Texture*)=nullptr;
 void (*unload)(Texture*)=nullptr;
 bool (*initResource)(Texture*,const std::string&,float)=nullptr;
 bool (*initFile)(Texture*,const std::string&,ImageType,float)=nullptr;
 std::string (*path)(const std::string&,const std::string&)=nullptr;
 std::string (*cache)(const std::string&,bool)=nullptr;
 bool (*vfs)(const std::string&,std::string*)=nullptr;
 void* (*read)(const std::string&,unsigned*)=nullptr;
 void (*release)(void*)=nullptr;
 RC* (*current)()=nullptr;
 bool (*vk)(RC*)=nullptr;
 bool (*vkUpload)(RC*,Texture*,const void*,int,int,int,const int*)=nullptr;
 bool (*vkUpdate)(RC*,Texture*,const void*,int,int)=nullptr;
 bool (*gpu)(const Texture*)=nullptr;
 bool (*initData)(Texture*,const void*,int,int,PixelFormat)=nullptr;
 VM& (*manager)()=nullptr;
 void (*unregister)(VM*,Texture*)=nullptr;
 void (*parentLoad)(Texture*)=nullptr;
};
struct Stream {
 Texture* root=nullptr;std::string path;int width=0,height=0;
 std::unique_ptr<Video> video;
 std::unique_ptr<GifFrames> gif;
 std::vector<uint8_t> last;
 double bound=0,active=0,served=0,retry=0;
 unsigned failures=0;
 RC* context=nullptr;EGLContext egl=EGL_NO_CONTEXT;
 GLuint glName=0;
 bool pendingUpload=false;bool isGif=false;
};
struct State {
 Host h;std::recursive_mutex mutex;std::map<AD*,Stream> streams;
 std::map<Texture*,AD*> owners;std::vector<void*> hooks;
 double clock=0,capacityRetry=0;size_t capacity=DecoderBudget{}.sessions;
 bool installed=false,quiescing=false;
};
static State& r(){static auto* s=new State;return *s;}
template<typename T>static bool sym(void* host,T& out,const char* name){
 out=reinterpret_cast<T>(dlsym(host,name));if(!out)WARN("ReCaver missing %s",name);return out!=nullptr;
}
static bool readBytes(const std::string& p,std::vector<uint8_t>& out,size_t limit){
 auto& h=r().h;unsigned n=0;
 void* b=h.read(p,&n);
 if(b){bool ok=n>0&&n<=limit;if(ok){auto* a=static_cast<uint8_t*>(b);out.assign(a,a+n);}h.release(b);return ok;}
 std::string disk=p;if(h.vfs){std::string resolved;if(h.vfs(p,&resolved))disk=resolved;}
 int fd=::open(disk.c_str(),O_RDONLY|O_CLOEXEC);if(fd<0)return false;
 struct stat st{};bool ok=fstat(fd,&st)==0&&S_ISREG(st.st_mode)&&st.st_size>0&&uint64_t(st.st_size)<=limit;
 if(ok){out.resize(size_t(st.st_size));size_t pos=0;while(pos<out.size()){ssize_t q=::read(fd,out.data()+pos,out.size()-pos);if(q<0&&errno==EINTR)continue;if(q<=0){ok=false;break;}pos+=size_t(q);}}
 ::close(fd);return ok;
}
static int mediaFd(const std::string& p,int64_t& size){
 size=0;auto& h=r().h;
 std::string disk=p;
 // VFS must take precedence over the base resource path.
 if(h.vfs){std::string resolved;if(h.vfs(p,&resolved))disk=resolved;}
 int fd=::open(disk.c_str(),O_RDONLY|O_CLOEXEC);
 if(fd>=0){struct stat st{};if(fstat(fd,&st)==0&&S_ISREG(st.st_mode)&&st.st_size>0&&st.st_size<=128ll*1024*1024){size=st.st_size;return fd;}::close(fd);}
 std::vector<uint8_t> bytes;if(!readBytes(p,bytes,128u*1024*1024))return -1;
 const std::string dir=h.cache("ReMedia",true);if(dir.empty())return -1;
 std::string pattern=dir+"/media-XXXXXX";std::vector<char> name(pattern.begin(),pattern.end());name.push_back(0);
 fd=mkstemp(name.data());if(fd<0)return -1;
 if(unlink(name.data())!=0){::close(fd);return -1;}fcntl(fd,F_SETFD,FD_CLOEXEC);
 size_t pos=0;while(pos<bytes.size()){ssize_t q=write(fd,bytes.data()+pos,bytes.size()-pos);if(q<0&&errno==EINTR)continue;if(q<=0){::close(fd);return -1;}pos+=size_t(q);}
 if(lseek(fd,0,SEEK_SET)<0){::close(fd);return -1;}size=bytes.size();return fd;
}
static bool validContext(RC* c){return c&&((r().h.vk&&r().h.vk(c))||eglGetCurrentContext()!=EGL_NO_CONTEXT);}
static bool isVk(RC* c){return c&&r().h.vk&&r().h.vk(c);}
static Texture* root(Texture* t){for(int i=0;t&&t->Parent()&&i<32;++i)t=t->Parent();return t&&!t->Parent()?t:nullptr;}
static void poster(const std::string& path,int w,int h,std::vector<uint8_t>& pixels){
 std::vector<uint8_t> bytes;int pw=0,ph=0;
 if(readBytes(path.substr(0,path.size()-4)+".png",bytes,64u*1024*1024)&&decodePng(bytes.data(),bytes.size(),true,pixels,pw,ph)&&pw==w&&ph==h)return;
 pixels.assign(size_t(w)*h*4,0);for(size_t i=3;i<pixels.size();i+=4)pixels[i]=255;
}
}
namespace Caver {
// Friends added to the exact released headers without altering their layout.
// The native decoder manager owns this object and invokes its hooked methods.
struct ReMediaPatchAccess {
 static bool installImage(remedia::Stream& e, float scale){
  using namespace remedia;auto& h=r().h;auto* t=e.root;RC* c=h.current();if(!validContext(c)||e.last.empty())return false;
  const int w=e.width,hh=e.height;bool vk=isVk(c);
  const auto oldFormat=t->m_pixelFormat;t->m_pixelFormat=PixelFormatRGBA8888;
  bool ok=false;
  if(vk){
   const int sampler[]={GL_LINEAR,GL_LINEAR,GL_CLAMP_TO_EDGE,GL_CLAMP_TO_EDGE};
   ok=h.vkUpload(c,t,e.last.data(),w,hh,PixelFormatRGBA8888,sampler);
   if(ok){t->m_glTexture=0;t->m_paddedWidth=w;t->m_paddedHeight=hh;t->m_uvTransform[0]=t->m_uvTransform[1]=0;t->m_uvTransform[2]=t->m_uvTransform[3]=1;}
  }else{
   ok=h.initData(t,e.last.data(),w,hh,PixelFormatRGBA8888);
   if(ok){
    GLint old=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&old);glBindTexture(GL_TEXTURE_2D,t->m_glTexture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D,GLuint(old));
   }
  }
  if(!ok){t->m_pixelFormat=oldFormat;return false;}
  t->m_scale=scale;t->m_subRect=Rectangle{0,0,w/scale,hh/scale};
  t->m_field104=t->m_paddedWidth*t->m_paddedHeight*4;
  if(t->m_delegate)t->m_delegate->TextureLoaded(t);
  for(auto& child:t->m_subtextures)if(child)h.parentLoad(child.get());
  e.context=c;e.egl=eglGetCurrentContext();e.glName=t->m_glTexture;e.pendingUpload=false;
  return true;
 }
 static bool imageAlive(const remedia::Stream& e){
  using namespace remedia;auto& h=r().h;RC* c=h.current();
  if(!validContext(c)||e.context!=c)return false;
  if(isVk(c))return h.gpu(e.root);
  return e.egl==eglGetCurrentContext()&&e.glName&&e.root->GLTexture()==e.glName&&glIsTexture(e.glName);
 }
 static bool upload(remedia::Stream& e){
  using namespace remedia;auto& h=r().h;auto* c=h.current();if(!validContext(c))return false;
  if(!imageAlive(e))return installImage(e,e.root->m_scale);
  if(isVk(c))return h.vkUpdate(c,e.root,e.last.data(),e.width,e.height);
  GLint binding=0,alignment=4;glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);glGetIntegerv(GL_UNPACK_ALIGNMENT,&alignment);
  glBindTexture(GL_TEXTURE_2D,e.glName);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
  glTexSubImage2D(GL_TEXTURE_2D,0,0,0,e.width,e.height,GL_RGBA,GL_UNSIGNED_BYTE,e.last.data());
  glPixelStorei(GL_UNPACK_ALIGNMENT,alignment);glBindTexture(GL_TEXTURE_2D,GLuint(binding));return true;
 }
 static bool open(AndroidVideoDecoder* d,Texture* t,const std::string& p,float scale){
  using namespace remedia;auto& s=r();std::lock_guard<std::recursive_mutex> lock(s.mutex);
  if(s.quiescing||(!suffix(p,".mp4")&&!suffix(p,".gif")))return s.h.open(d,t,p,scale);
  // Avoid ever operating on a preexisting native codec with our sidecar.
  if(d->m_initialized)return true;
  Stream e;e.root=t;e.path=p;e.isGif=suffix(p,".gif");
  if(!t||!std::isfinite(scale)||scale<=0)return false;
  if(e.isGif){
   std::vector<uint8_t> bytes;e.gif=std::make_unique<GifFrames>();
   if(!readBytes(p,bytes,32u*1024*1024)||!decodeGif(bytes.data(),bytes.size(),true,*e.gif))return false;
   e.width=e.gif->width;e.height=e.gif->height;e.last.assign(e.gif->frame(),e.gif->frame()+e.gif->frameBytes());
  }else{
   int64_t bytes=0;int fd=mediaFd(p,bytes);
   if(!Video::probeFd(fd,bytes,e.width,e.height)){WARN("ReCaver video probe failed: %s",p.c_str());return false;}
   poster(p,e.width,e.height,e.last);
  }
  if(!installImage(e,scale)){WARN("ReCaver native initial texture upload failed: %s",p.c_str());return false;}
  d->m_texture=t;d->m_scale=scale;d->m_width=e.width;d->m_height=e.height;
  d->m_potW=t->m_paddedWidth;d->m_potH=t->m_paddedHeight;d->m_textureId=t->GLTexture();
  d->m_initialized=true;d->m_fps=e.isGif?float(e.gif->ends.size()/e.gif->ends.back()):30.0f;
  // The real VideoManager registers this native decoder after Open returns.
  e.bound=nowSeconds();s.owners[t]=d;s.streams.emplace(d,std::move(e));
  LOG("ReCaver native decoder registered (%s): %s",isVk(s.h.current())?"Vulkan":"GLES",p.c_str());return true;
 }
 static void close(AndroidVideoDecoder* d){
  using namespace remedia;auto& s=r();std::lock_guard<std::recursive_mutex> lock(s.mutex);
  auto it=s.streams.find(d);if(it==s.streams.end()){s.h.close(d);return;}
  auto o=s.owners.find(it->second.root);if(o!=s.owners.end()&&o->second==d)s.owners.erase(o);
  s.streams.erase(it);
  // Texture owns its backend image. Original Close would double-delete GL.
  d->m_initialized=false;d->m_textureId=0;d->m_texture=nullptr;d->m_hasNewFrame=false;d->m_sawInputEOS=false;
 }
 static void update(AndroidVideoDecoder* d,float dt){
  using namespace remedia;auto& s=r();std::lock_guard<std::recursive_mutex> lock(s.mutex);
  auto it=s.streams.find(d);if(it==s.streams.end()){s.h.update(d,dt);return;}
  auto& e=it->second;if(!(dt>0)||!validContext(s.h.current())||s.clock-e.bound>0.45)return;
  auto own=s.owners.find(e.root);if(own==s.owners.end()||own->second!=d)return;
  if(e.gif){if(e.gif->advance(dt)){e.last.assign(e.gif->frame(),e.gif->frame()+e.gif->frameBytes());e.pendingUpload=true;}}
  if(e.video){
   const bool ready=e.video->pump(s.clock);
   if(!e.video->healthy()){e.video.reset();e.retry=s.clock+5;}
   else if(ready){e.last=e.video->frame();e.pendingUpload=true;}
  }
  if(e.pendingUpload||!imageAlive(e)){
   if(upload(e)){e.pendingUpload=false;d->m_textureId=e.root->GLTexture();}
  }
 }
};
}
namespace remedia {
using Patch=Caver::ReMediaPatchAccess;
static void updateAll(VM* vm,float dt){
 auto& s=r();{
  std::lock_guard<std::recursive_mutex> lock(s.mutex);s.clock=nowSeconds();
  if(s.quiescing){s.h.updateAll(vm,dt);return;}
  if(s.capacityRetry&&s.clock>=s.capacityRetry){s.capacity=DecoderBudget{}.sessions;s.capacityRetry=0;}
  std::vector<AD*> keys;std::vector<DecoderDemand> demands;
  for(auto& pair:s.streams){
   auto& e=pair.second;if(e.isGif)continue;
   auto owner=s.owners.find(e.root);
   bool visible=dt>0&&validContext(s.h.current())&&owner!=s.owners.end()&&owner->second==pair.first&&s.clock-e.bound<=0.45;
   keys.push_back(pair.first);demands.push_back({size_t(e.width)*e.height,visible,bool(e.video),e.active,e.served,e.retry});
  }
  DecoderBudget b;b.sessions=s.capacity;auto plan=planDecoders(demands,s.clock,b);
  for(auto i:plan.stop)s.streams.at(keys[i]).video.reset();
  if(plan.start<keys.size()){
   auto& e=s.streams.at(keys[plan.start]);auto decoder=std::make_unique<Video>();int64_t bytes=0;int fd=mediaFd(e.path,bytes);
   if(decoder->openFd(fd,bytes)&&decoder->width==e.width&&decoder->height==e.height){
    e.video=std::move(decoder);e.active=e.served=s.clock;e.failures=0;
   }else{
    e.retry=s.clock+std::min(12.0,2.0*double(++e.failures));size_t active=0;
    for(auto& p:s.streams)if(p.second.video)++active;
    if(active){s.capacity=std::min(s.capacity,active);s.capacityRetry=s.clock+8;}
   }
  }
 }
 // Engine still owns ordering and dispatch, including unpatched decoder classes.
 s.h.updateAll(vm,dt);
}
static void bind(RC* ctx,Texture* t){
 auto& s=r();{std::lock_guard<std::recursive_mutex> lock(s.mutex);auto it=s.owners.find(root(t));if(it!=s.owners.end()){auto stream=s.streams.find(it->second);if(stream!=s.streams.end())stream->second.bound=nowSeconds();}}
 s.h.bind(ctx,t);
}
static void unload(Texture* t){
 auto& s=r();{std::lock_guard<std::recursive_mutex> lock(s.mutex);
  if(s.owners.count(t))s.h.unregister(&s.h.manager(),t);
 }s.h.unload(t);
}
static bool initFile(Texture* t,const std::string& path,ImageType ty,float scale){
 auto& h=r().h;return h.initFile(t,path,suffix(path,".gif")?ImageTypeVideo:ty,scale);
}
static bool initResource(Texture* t,const std::string& name,float scale){
 auto& h=r().h;
 if(suffix(name,".gif")||suffix(name,".mp4")){
  if(h.initFile(t,h.path(name,""),ImageTypeVideo,scale)||h.initFile(t,name,ImageTypeVideo,scale))return true;
 }else if(name.find_last_of('.')==std::string::npos){
  // Preserve native MP4 precedence, then try GIF before static image lookup.
  if(h.initFile(t,h.path(name,"mp4"),ImageTypeVideo,scale)||h.initFile(t,h.path(name,"gif"),ImageTypeVideo,scale))return true;
 }
 return h.initResource(t,name,scale);
}
static void rollback(){
 auto& s=r();s.quiescing=true;std::vector<void*> failed;
 for(auto i=s.hooks.rbegin();i!=s.hooks.rend();++i)if(!s.h.unhook(*i))failed.push_back(*i);
 s.hooks.assign(failed.rbegin(),failed.rend());s.installed=false;
 if(!failed.empty()){
  // Never unload code still referenced by a failed native unhook.
  Dl_info info{};if(dladdr(reinterpret_cast<void*>(&rollback),&info)&&info.dli_fname)
   (void)dlopen(info.dli_fname,RTLD_NOW|RTLD_NOLOAD|RTLD_NODELETE);
  WARN("ReCaver NativeHook rollback incomplete; process restart required");
 }
}
bool activateRecaver(void* host){
 auto& s=r();std::lock_guard<std::recursive_mutex> lock(s.mutex);
 if(s.installed||!s.hooks.empty())return true;
 using Description=const char*(*)();auto description=reinterpret_cast<Description>(dlsym(host,"_ZN5Caver9BuildInfo11DescriptionEv"));
 const char* version=description?description():nullptr;
 if(!affected(version)){LOG("ReCaver compatibility inactive (newer/unknown version): %s",version?version:"unknown");return true;}
 auto& h=s.h;bool ok=true;
 #define R(field,name) ok=sym(host,h.field,name)&&ok
 R(hook,"_ZN5Caver3Mod10NativeHook12HookFunctionEPvS2_PS2_");
 R(unhook,"_ZN5Caver3Mod10NativeHook12UnhookHandleEPv");
 R(path,"_ZN5Caver21PathForResourceOfTypeERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEES8_");
 R(cache,"_ZN5Caver22PathForCachesDirectoryERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEb");
 R(read,"_ZN5Caver29NewByteBufferFromAndroidAssetERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEPj");
 R(release,"_ZdaPv");
 R(current,"_ZN5Caver16RenderingContext14CurrentContextEv");
 R(gpu,"_ZNK5Caver7Texture11HasGpuImageEv");
 R(initData,"_ZN5Caver7Texture15TryInitWithDataEPKviiNS_11PixelFormatE");
 R(manager,"_ZN5Caver12VideoManager8InstanceEv");
 R(unregister,"_ZN5Caver12VideoManager17UnregisterDecoderEPNS_7TextureE");
 R(parentLoad,"_ZN5Caver7Texture21LoadFromParentTextureEv");
 R(vfs,"_ZN5Caver3Mod14ResolveVFSPathERKNSt6__ndk112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEEPS7_");
 R(vk,"_ZN5Caver21VulkanIsVulkanContextEPNS_16RenderingContextE");
 R(vkUpload,"_ZN5Caver26VulkanBackendUploadTextureEPNS_16RenderingContextEPNS_7TextureEPKviiiPKi");
 R(vkUpdate,"_ZN5Caver24VulkanBackendUpdateRGBA8EPNS_16RenderingContextEPNS_7TextureEPKvii");
 #undef R
 struct H{const char* name;void* repl;void** orig;void* target=nullptr;};
 H hooks[]={
  {"_ZN5Caver19AndroidVideoDecoder4OpenEPNS_7TextureERKNSt6__ndk112basic_stringIcNS3_11char_traitsIcEENS3_9allocatorIcEEEEf",reinterpret_cast<void*>(&Patch::open),reinterpret_cast<void**>(&h.open)},
  {"_ZN5Caver19AndroidVideoDecoder5CloseEv",reinterpret_cast<void*>(&Patch::close),reinterpret_cast<void**>(&h.close)},
  {"_ZN5Caver19AndroidVideoDecoder6UpdateEf",reinterpret_cast<void*>(&Patch::update),reinterpret_cast<void**>(&h.update)},
  {"_ZN5Caver12VideoManager9UpdateAllEf",reinterpret_cast<void*>(&updateAll),reinterpret_cast<void**>(&h.updateAll)},
  {"_ZN5Caver16RenderingContext11BindTextureEPNS_7TextureE",reinterpret_cast<void*>(&bind),reinterpret_cast<void**>(&h.bind)},
  {"_ZN5Caver7Texture6UnloadEv",reinterpret_cast<void*>(&unload),reinterpret_cast<void**>(&h.unload)},
  {"_ZN5Caver7Texture12InitWithFileERKNSt6__ndk112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEENS_9ImageTypeEf",reinterpret_cast<void*>(&initFile),reinterpret_cast<void**>(&h.initFile)},
  {"_ZN5Caver7Texture16InitWithResourceERKNSt6__ndk112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEEf",reinterpret_cast<void*>(&initResource),reinterpret_cast<void**>(&h.initResource)}
 };
 for(auto& e:hooks){e.target=dlsym(host,e.name);if(!e.target){WARN("ReCaver missing hook %s",e.name);ok=false;}}
 if(!ok){WARN("ReCaver compatibility refused: incomplete engine interface");return true;}
 for(auto& e:hooks){auto token=h.hook(e.target,e.repl,e.orig);if(token)s.hooks.push_back(token);if(!token||!*e.orig){WARN("ReCaver NativeHook failed: %s",e.name);rollback();return true;}}
 s.quiescing=false;s.installed=true;LOG("ReCaver media compatibility active through NativeHook: %s",version);return true;
}
void shutdownRecaver(){
 auto& s=r();std::lock_guard<std::recursive_mutex> lock(s.mutex);if(!s.installed&&s.hooks.empty())return;
 s.quiescing=true;
 // Native manager owns decoder lifetime. Close all patched objects before
 // removing hooks so no patched decoder retains a live codec at unload.
 while(!s.streams.empty())Patch::close(s.streams.begin()->first);
 s.owners.clear();rollback();
}
}
