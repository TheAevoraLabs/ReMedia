// ReMedia: independent media extension for stock Swordigo 1.4.13.
// All native calls use exact symbol identities and public ReCaver SDK types.
#include <caver/render/Texture.h>
#include <caver/render/Image.h>
#include <caver/core/ResourceFetch.h>
#include "Png.hpp"
#include "Gif.hpp"
#include "RecaverPatch.hpp"
#include "Video.hpp"
#include "DecoderScheduler.hpp"
#include "HookBackend.hpp"
#include <android/log.h>
#include <jni.h>
#include <dlfcn.h>
#include <link.h>
#include <elf.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <array>
#include <atomic>
#include <cstring>
#include <cmath>
#include <cerrno>
#include <memory>
#include <mutex>
#include <map>
#include <string>
#include <vector>
using Caver::Texture;using Caver::Image;using Caver::ImageType;
namespace Caver { class CaverShell; class RenderingContext; }
namespace remedia {
#define ILOG(...) __android_log_print(ANDROID_LOG_INFO,"ReMedia",__VA_ARGS__)
#define WLOG(...) __android_log_print(ANDROID_LOG_WARN,"ReMedia",__VA_ARGS__)
constexpr double kVisibleGrace=0.45;
constexpr size_t kMaxFile=128u*1024*1024;
static const char kHost[]="libswordigo.so";
static const char kInitResource[]="_ZN5Caver7Texture16InitWithResourceERKNSt6__ndk112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEEf";
static const char kInitFile[]="_ZN5Caver7Texture12InitWithFileERKNSt6__ndk112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEENS_9ImageTypeEf";
static const char kImageLoad[]="_ZN5Caver5Image12LoadFromFileERKNSt6__ndk112basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEENS_9ImageTypeEb";
static const char kParentLoad[]="_ZN5Caver7Texture21LoadFromParentTextureEv";
static const char kLoad[]="_ZN5Caver7Texture4LoadEv",kUnload[]="_ZN5Caver7Texture6UnloadEv",kDestroy[]="_ZN5Caver7TextureD1Ev";
static const char kRender[]="_ZN5Caver10CaverShell6RenderEPNS_16RenderingContextE";
static const char kBindTexture[]="_ZN5Caver16RenderingContext11BindTextureEPNS_7TextureE";
static const char kCreate[]="_ZN5Caver5Image6CreateEiiNS_11PixelFormatE";
static const char kPath[]="_ZN5Caver21PathForResourceOfTypeERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEES8_";
static const char kRead[]="_ZN5Caver29NewByteBufferFromAndroidAssetERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEPj";
static const char kCache[]="_ZN5Caver22PathForCachesDirectoryERKNSt6__ndk112basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEb";
#if defined(__aarch64__)
constexpr uint8_t expectedId[]={0xe8,0x73,0xfd,0xc8,0x63,0xac,0x0e,0x1f,0x90,0xdb,0x78,0xfc,0xc3,0x85,0xf1,0x16,0x88,0x93,0xa4,0x43};
#elif defined(__arm__)
constexpr uint8_t expectedId[]={0x88,0x25,0x13,0x7e,0xb6,0x6a,0x6b,0xd9,0xa6,0xa6,0xc3,0xc0,0x88,0xb1,0x7c,0xa8,0x87,0x6f,0xbc,0x95};
#else
#error ReMedia supports Android ARM only
#endif
struct HostId{uintptr_t bias=0;bool exact=false;};
static int identify(dl_phdr_info* i,size_t,void* out) {
 const char* name=i->dlpi_name;if(!name||!*name)return 0;
 const char* leaf=strrchr(name,'/');if(strcmp(leaf?leaf+1:name,kHost))return 0;
 auto& h=*static_cast<HostId*>(out);h.bias=i->dlpi_addr;
 for(int j=0;j<i->dlpi_phnum;++j){const auto& ph=i->dlpi_phdr[j];if(ph.p_type!=PT_NOTE)continue;
  auto* p=reinterpret_cast<const uint8_t*>(i->dlpi_addr+ph.p_vaddr);size_t left=ph.p_memsz;
  while(left>=sizeof(ElfW(Nhdr))){
   ElfW(Nhdr) n;memcpy(&n,p,sizeof n);p+=sizeof n;left-=sizeof n;
   if(n.n_namesz>left||n.n_descsz>left)break;
   size_t ns=(size_t(n.n_namesz)+3)&~size_t(3),ds=(size_t(n.n_descsz)+3)&~size_t(3);
   if(ns>left||ds>left-ns)break;
   if(n.n_type==NT_GNU_BUILD_ID&&n.n_namesz==4&&n.n_descsz==sizeof expectedId&&!memcmp(p,"GNU",4)){
    h.exact=!memcmp(p+ns,expectedId,sizeof expectedId);return 1;}
   p+=ns+ds;left-=ns+ds;
  }
 }return 1;
}
using InitResource=bool(*)(Texture*,const std::string&,float);
using InitFile=bool(*)(Texture*,const std::string&,ImageType,float);
using ImageLoad=bool(*)(Image*,const std::string&,ImageType,bool);
using Load=bool(*)(Texture*);
using TextureVoid=void(*)(Texture*);
using Render=void(*)(Caver::CaverShell*,Caver::RenderingContext*);
using BindTexture=void(*)(Caver::RenderingContext*,Texture*);
using Create=void(*)(Image*,int,int,Caver::PixelFormat);
using Path=std::string(*)(const std::string&,const std::string&);
using Read=void*(*)(const std::string&,unsigned*);
using Cache=std::string(*)(const std::string&,bool);
using Delete=void(*)(void*);
struct Api {
 InitResource origResource=nullptr;InitFile origFile=nullptr;ImageLoad origImage=nullptr;
 Load origLoad=nullptr;TextureVoid origUnload=nullptr,origDestroy=nullptr;Render origRender=nullptr;BindTexture origBindTexture=nullptr;
 Create create=nullptr;TextureVoid parentLoad=nullptr;Path path=nullptr;Read read=nullptr;Cache cache=nullptr;Delete release=nullptr;
};
static Api api;
struct MediaInfo {std::string path;int width=0,height=0;std::unique_ptr<GifFrames> gif;};
struct MediaTexture {
 MediaInfo info;
 GLuint textureId=0;
 EGLContext context=EGL_NO_CONTEXT;
 double lastBound=0,activeSince=0,lastServed=0,retryAt=0;
 unsigned failures=0;
 std::unique_ptr<Video> decoder;
};
struct State {
 std::recursive_mutex mutex;
 std::map<Texture*,MediaTexture> video;
 double frameTime=0,capacityRetry=0;
 size_t capacity=DecoderBudget{}.sessions;
 std::vector<void*> hooks;
 HookBackend backend;
 void* host=nullptr;
 enum Mode{None,Vanilla,ReCaver,Unsupported} mode=None;
};
static State& state(){static auto* s=new State;return *s;} // process lifetime, no static codec destruction at exit
static bool ends(const std::string& s,const char* ext){
 size_t k=strlen(ext);if(s.size()<k)return false;
 for(size_t i=0;i<k;++i){char a=s[s.size()-k+i];if(a>='A'&&a<='Z')a=char(a+32);if(a!=ext[i])return false;}return true;
}
static bool png(const std::string& p){return ends(p,".png")&&!ends(p,".tex.png");}
static bool mp4(const std::string& p){return ends(p,".mp4");}
static bool gif(const std::string& p){return ends(p,".gif");}
static bool animated(const std::string& p){return mp4(p)||gif(p);}
static Texture* root(Texture* p){for(int i=0;p&&p->Parent()&&i<32;++i)p=p->Parent();return p&&!p->Parent()?p:nullptr;}
static void forget(Texture* t){auto& s=state();std::lock_guard<std::recursive_mutex> l(s.mutex);s.video.erase(t);}
struct HostBytes {
 void* b=nullptr;unsigned n=0;
 ~HostBytes(){if(b)api.release(b);}
};
static bool readBytes(const std::string& p,std::vector<uint8_t>& data,size_t limit){
 HostBytes b;b.b=api.read(p,&b.n);
 if(b.b&&b.n){if(b.n>limit)return false;const auto* a=static_cast<const uint8_t*>(b.b);data.assign(a,a+b.n);return true;}
 int fd=open(p.c_str(),O_RDONLY|O_CLOEXEC);if(fd<0)return false;
 struct stat st{};bool ok=fstat(fd,&st)==0&&S_ISREG(st.st_mode)&&st.st_size>0&&uint64_t(st.st_size)<=limit;
 if(ok){data.resize(size_t(st.st_size));size_t pos=0;while(pos<data.size()){ssize_t n=read(fd,data.data()+pos,data.size()-pos);if(n<0&&errno==EINTR)continue;if(n<=0){ok=false;break;}pos+=size_t(n);}}
 close(fd);return ok;
}
static int mediaFd(const std::string& p,int64_t& length){
 // Resolve through the game's own asset reader first, preserving Kiwi's VFS;
 // expose the resulting copy as a private unlinked seekable FD for MediaExtractor.
 std::vector<uint8_t> v;if(!readBytes(p,v,kMaxFile))return -1;
 std::string dir=api.cache("ReMedia",true);if(dir.empty())return -1;
 std::string pattern=dir+"/media-XXXXXX";std::vector<char> name(pattern.begin(),pattern.end());name.push_back(0);
 int fd=mkstemp(name.data());if(fd<0)return -1;
 if(unlink(name.data())!=0){close(fd);return -1;}
 fcntl(fd,F_SETFD,FD_CLOEXEC);size_t written=0;
 while(written<v.size()){ssize_t n=write(fd,v.data()+written,v.size()-written);if(n<0&&errno==EINTR)continue;if(n<=0){close(fd);return -1;}written+=size_t(n);}
 if(lseek(fd,0,SEEK_SET)<0){close(fd);return -1;}length=v.size();return fd;
}
struct LoadScope {Texture* owner;std::unique_ptr<MediaInfo> prepared;};
static thread_local LoadScope* current=nullptr;
static bool initFileHook(Texture* t,const std::string& path,ImageType type,float scale){
 if((png(path)||animated(path))&&std::isfinite(scale)&&scale>0){
  bool ok=api.origFile(t,path,Caver::ImageTypePNG,scale);if(ok)forget(t);return ok;
 }bool ok=api.origFile(t,path,type,scale);if(ok)forget(t);return ok;
}
static bool initResourceHook(Texture* t,const std::string& name,float scale){
 if(!std::isfinite(scale)||scale<=0)return api.origResource(t,name,scale);
 if(png(name)||animated(name)){
  if(initFileHook(t,api.path(name,""),Caver::ImageTypePNG,scale)||initFileHook(t,name,Caver::ImageTypePNG,scale))return true;
 }else if(!ends(name,".pvr")&&!ends(name,".tex")&&!ends(name,".tex.png")){
  // MP4 then PNG, stock .tex/.pvr otherwise. Only matching resource stems.
  for(const char* ext:{"mp4","gif","png"})if(initFileHook(t,api.path(name,ext),Caver::ImageTypePNG,scale))return true;
 }
 bool ok=api.origResource(t,name,scale);if(ok)forget(t);return ok;
}
static bool assign(Image* i,int w,int h,const std::vector<uint8_t>& p,bool premultiplied){
 if(!i||!dimensions(w,h)||p.size()!=size_t(w)*h*4)return false;
 api.create(i,w,h,Caver::PixelFormatRGBA8888);
 if(!i->m_data||i->m_dataSize!=int(p.size()))return false;
 memcpy(i->m_data,p.data(),p.size());i->m_premultipliedAlpha=premultiplied;return true;
}
static bool imageHook(Image* i,const std::string& p,ImageType type,bool flip) {
 if(type!=Caver::ImageTypePNG)return api.origImage(i,p,type,flip);
 if(gif(p)){
  if(!current||!current->owner||!flip)return false;
  std::vector<uint8_t> bytes;auto v=std::make_unique<MediaInfo>();v->path=p;v->gif=std::make_unique<GifFrames>();
  if(!readBytes(p,bytes,32u*1024*1024)||!decodeGif(bytes.data(),bytes.size(),flip,*v->gif)){WLOG("GIF decode rejected: %s",p.c_str());return false;}
  v->width=v->gif->width;v->height=v->gif->height;
  std::vector<uint8_t> first(v->gif->frame(),v->gif->frame()+v->gif->frameBytes());
  if(!assign(i,v->width,v->height,first,true))return false;
  current->prepared=std::move(v);ILOG("GIF registered: %s",p.c_str());return true;
 }
 if(mp4(p)){
  if(!current||!current->owner||!flip)return false;
  int64_t length=0;int fd=mediaFd(p,length);
  auto v=std::make_unique<MediaInfo>();v->path=p;
  // Size probing does not open a MediaCodec instance. All valid videos can
  // register their native texture, even when the working decoder pool is busy.
  const bool valid=Video::probeFd(fd,length,v->width,v->height);
  std::vector<uint8_t> bytes,poster;int w=0,h=0;
  const std::string posterPath=p.substr(0,p.size()-4)+".png";
  bool hasPoster=readBytes(posterPath,bytes,64u*1024*1024)&&decodePng(bytes.data(),bytes.size(),flip,poster,w,h);
  if(!valid){WLOG("MP4 metadata unavailable: %s",p.c_str());return hasPoster&&assign(i,w,h,poster,true);}
  if(!hasPoster||w!=v->width||h!=v->height){
   poster.assign(size_t(v->width)*v->height*4,0);
   for(size_t k=3;k<poster.size();k+=4)poster[k]=255;
  }
  if(!assign(i,v->width,v->height,poster,true))return false;
  current->prepared=std::move(v);ILOG("MP4 registered (lazy decoder): %s",p.c_str());return true;
 }
 if(png(p)){
  std::vector<uint8_t> encoded,rgba;int w=0,h=0;
  if(!readBytes(p,encoded,64u*1024*1024)||!decodePng(encoded.data(),encoded.size(),flip,rgba,w,h)){WLOG("PNG decode failed: %s",p.c_str());return false;}
  return assign(i,w,h,rgba,flip);
 }
 return api.origImage(i,p,type,flip);
}
static bool loadHook(Texture* t){
 Texture* r=root(t);if(!r||!animated(r->ResourcePath()))return api.origLoad(t);
 auto& s=state();{std::lock_guard<std::recursive_mutex> l(s.mutex);auto it=s.video.find(r);
  if(t!=r&&it!=s.video.end()&&r->GLTexture()&&t->Parent()->GLTexture()==r->GLTexture()&&it->second.context==eglGetCurrentContext()){api.parentLoad(t);return true;}
  s.video.erase(r);
 }
 LoadScope scope{r,{}};LoadScope* previous=current;current=&scope;
 bool ok=api.origLoad(t);current=previous;
 if(ok&&scope.prepared&&r->GLTexture()&&eglGetCurrentContext()!=EGL_NO_CONTEXT){
  MediaTexture v;v.info=std::move(*scope.prepared);v.textureId=r->GLTexture();v.context=eglGetCurrentContext();
  std::lock_guard<std::recursive_mutex> l(s.mutex);s.video[r]=std::move(v);
 }
 return ok;
}
static void unloadHook(Texture* t){forget(t);api.origUnload(t);}
static void destroyHook(Texture* t){forget(t);api.origDestroy(t);}
static void bindTextureHook(Caver::RenderingContext* ctx,Texture* t){
 // Use the real engine draw binding, not texture loading/refcounts, to
 // distinguish visible surfaces from the texture library's retained cache.
 if(t){
  auto& s=state();std::lock_guard<std::recursive_mutex> l(s.mutex);
  Texture* r=root(t);auto it=s.video.find(r);
  if(it!=s.video.end()&&it->second.context==eglGetCurrentContext()&&it->second.textureId==r->GLTexture())
   it->second.lastBound=s.frameTime>0?s.frameTime:nowSeconds();
 }
 api.origBindTexture(ctx,t);
}
static void renderHook(Caver::CaverShell* shell,Caver::RenderingContext* ctx){
 auto context=eglGetCurrentContext();
 {
  auto& s=state();std::lock_guard<std::recursive_mutex> l(s.mutex);
  const double now=nowSeconds();s.frameTime=now;
  if(s.capacityRetry&&now>=s.capacityRetry){s.capacity=DecoderBudget{}.sessions;s.capacityRetry=0;}
  if(context==EGL_NO_CONTEXT){
   for(auto& pair:s.video)pair.second.decoder.reset();
  }else if(!s.video.empty()){
   std::vector<Texture*> keys;std::vector<DecoderDemand> demand;
   keys.reserve(s.video.size());demand.reserve(s.video.size());
   for(auto& pair:s.video){
    auto& e=pair.second;
    const bool valid=e.context==context&&e.textureId&&pair.first->GLTexture()==e.textureId;
    const bool visible=valid&&e.lastBound>0&&now-e.lastBound<=kVisibleGrace;
    if(e.info.gif)continue;
    keys.push_back(pair.first);
    demand.push_back({size_t(e.info.width)*e.info.height,visible,bool(e.decoder),e.activeSince,e.lastServed,e.retryAt});
   }
   DecoderBudget budget;budget.sessions=s.capacity;
   auto plan=planDecoders(demand,now,budget);
   for(auto i:plan.stop){
    auto& e=s.video.at(keys[i]);e.decoder.reset();
    ILOG("MP4 decoder suspended: %s",e.info.path.c_str());
   }
   if(plan.start<keys.size()){
    auto& e=s.video.at(keys[plan.start]);
    auto v=std::make_unique<Video>();int64_t length=0;int fd=mediaFd(e.info.path,length);
    const bool opened=v->openFd(fd,length);
    if(opened&&v->width==e.info.width&&v->height==e.info.height){
     e.decoder=std::move(v);e.activeSince=e.lastServed=now;e.failures=0;e.retryAt=0;
     ILOG("MP4 decoder activated: %s (%dx%d)",e.info.path.c_str(),e.info.width,e.info.height);
    }else{
     ++e.failures;e.retryAt=now+std::min(12.0,2.0*double(e.failures));
     // On a device with fewer codec slots than the conservative pool
     // budget, temporarily contract to its usable working set. The poster
     // remains registered and will be retried/rotated, never permanently lost.
     size_t active=0;for(auto& p:s.video)if(p.second.decoder)++active;
     if(!opened&&fd>=0&&active>0){s.capacity=std::min(s.capacity,active);s.capacityRetry=now+8;}
     WLOG("MP4 codec deferred (retry): %s",e.info.path.c_str());
    }
   }
   GLint old=0,alignment=4;bool saved=false;
   for(auto& pair:s.video){
    auto& e=pair.second;
    if(e.info.gif){
     if(e.context!=context||!e.textureId||pair.first->GLTexture()!=e.textureId||!glIsTexture(e.textureId)||e.lastBound<=0||now-e.lastBound>kVisibleGrace)continue;
     const double dt=e.lastServed>0?now-e.lastServed:0;e.lastServed=now;
     if(!e.info.gif->advance(dt))continue;
     if(!saved){glGetIntegerv(GL_TEXTURE_BINDING_2D,&old);glGetIntegerv(GL_UNPACK_ALIGNMENT,&alignment);saved=true;}
     glBindTexture(GL_TEXTURE_2D,e.textureId);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
     glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
     glTexSubImage2D(GL_TEXTURE_2D,0,0,0,e.info.width,e.info.height,GL_RGBA,GL_UNSIGNED_BYTE,e.info.gif->frame());continue;
    }
    if(!e.decoder)continue;
    if(e.context!=context||!e.textureId||pair.first->GLTexture()!=e.textureId||!glIsTexture(e.textureId)){
     e.decoder.reset();continue;
    }
    e.lastServed=now;
    auto& v=*e.decoder;
    const bool updated=v.pump(now);
    if(!v.healthy()){e.decoder.reset();e.retryAt=now+5;continue;}
    if(!updated)continue;
    if(!saved){glGetIntegerv(GL_TEXTURE_BINDING_2D,&old);glGetIntegerv(GL_UNPACK_ALIGNMENT,&alignment);saved=true;}
    glBindTexture(GL_TEXTURE_2D,e.textureId);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexSubImage2D(GL_TEXTURE_2D,0,0,0,v.width,v.height,GL_RGBA,GL_UNSIGNED_BYTE,v.frame().data());
   }
   if(saved){glPixelStorei(GL_UNPACK_ALIGNMENT,alignment);glBindTexture(GL_TEXTURE_2D,GLuint(old));}
  }
 }
 api.origRender(shell,ctx);
}
template<class T> static bool bind(void* h,T& out,const char* name){out=reinterpret_cast<T>(dlsym(h,name));if(!out)WLOG("Missing symbol: %s",name);return out!=nullptr;}
struct Hook {const char* name;void* replacement;void** original;void* target=nullptr;};
static void rollback(State& s){for(auto it=s.hooks.rbegin();it!=s.hooks.rend();++it)s.backend.remove(*it);s.hooks.clear();}
static bool activate(){
 auto& s=state();std::lock_guard<std::recursive_mutex> l(s.mutex);
 if(s.mode!=State::None)return s.mode!=State::Unsupported;
 if(!s.host)s.host=dlopen(kHost,RTLD_NOW|RTLD_NOLOAD);
 if(!s.host){WLOG("No Caver host yet; waiting for loader init");return false;}
 if(dlsym(s.host,"recaver_query_service_v1")||dlsym(s.host,"_ZN5Caver12VideoManager8InstanceEv")){
  s.mode=State::ReCaver;return activateRecaver(s.host);
 }
 HostId id;dl_iterate_phdr(identify,&id);
 if(!id.exact){s.mode=State::Unsupported;WLOG("Unknown vanilla ABI: no hooks installed");return false;}
 bool ok=bind(s.host,api.create,kCreate)&bind(s.host,api.parentLoad,kParentLoad)&bind(s.host,api.path,kPath)&bind(s.host,api.read,kRead)&bind(s.host,api.cache,kCache)&bind(s.host,api.release,"_ZdaPv");
 Hook h[]={
  {kInitFile,(void*)initFileHook,(void**)&api.origFile},
  {kInitResource,(void*)initResourceHook,(void**)&api.origResource},
  {kImageLoad,(void*)imageHook,(void**)&api.origImage},
  {kLoad,(void*)loadHook,(void**)&api.origLoad},
  {kUnload,(void*)unloadHook,(void**)&api.origUnload},
  {kDestroy,(void*)destroyHook,(void**)&api.origDestroy},
  {kRender,(void*)renderHook,(void**)&api.origRender},
  {kBindTexture,(void*)bindTextureHook,(void**)&api.origBindTexture}
 };
 for(auto& e:h){e.target=dlsym(s.host,e.name);if(!e.target){WLOG("Missing hook target: %s",e.name);ok=false;}}
 if(ok&&!s.backend.open()){WLOG("Kiwi shared GlossHook unavailable; no hooks installed");return false;}
 if(ok)for(auto& e:h){ILOG("Installing %s",e.name);void* a=s.backend.install(e.target,e.replacement,e.original);
  if(a)s.hooks.push_back(a);
  if(!a||!*e.original){WLOG("Hook installation failed: %s",e.name);ok=false;break;}}
 if(!ok){rollback(s);s.backend.close();s.mode=State::Unsupported;return false;}
 s.mode=State::Vanilla;ILOG("Stock 1.4.13 confirmed; Kiwi shared GlossHook; visibility-scheduled PNG + silent MP4 + GIF hooks active");return true;
}
static void shutdown(){
 auto& s=state();std::lock_guard<std::recursive_mutex> l(s.mutex);
 if(s.mode==State::Vanilla){rollback(s);s.video.clear();}
 if(s.mode==State::ReCaver)shutdownRecaver();
 s.backend.close();
 s.mode=State::None;if(s.host){dlclose(s.host);s.host=nullptr;}
}
}
#define API extern "C" __attribute__((visibility("default")))
API void mod_init(){remedia::activate();}
API void recaver_mod_init(){remedia::activate();}
API void recaver_mod_shutdown(){remedia::shutdown();}
API jint JNI_OnLoad(JavaVM*,void*){remedia::activate();return JNI_VERSION_1_6;}
API void JNI_OnUnload(JavaVM*,void*){remedia::shutdown();}
__attribute__((constructor)) static void boot(){remedia::activate();}
