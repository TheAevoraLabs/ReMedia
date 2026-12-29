#include "Png.hpp"
#include "Gif.hpp"
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_GIF
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 4096
#include <stb/stb_image.h>
namespace remedia {
bool decodePng(const uint8_t* p,size_t n,bool flipped,std::vector<uint8_t>& out,int& w,int& h){
 static const uint8_t sig[]={137,80,78,71,13,10,26,10};
 if(!p||n<sizeof(sig)||n>64u*1024*1024||memcmp(p,sig,sizeof(sig)))return false;
 int c=0;if(!stbi_info_from_memory(p,int(n),&w,&h,&c)||!dimensions(w,h))return false;
 stbi_uc* raw=stbi_load_from_memory(p,int(n),&w,&h,&c,4);
 if(!raw)return false;
 bool ok=copyRgba(raw,size_t(w)*h*4,w,h,flipped,flipped,out);
 stbi_image_free(raw);return ok;
}

// Validate the complete GIF block structure before stb allocates its
// composited frame array. Reject oversized, truncated and out-of-bounds images.
static bool gifShape(const uint8_t* p,size_t n,int& w,int& h,size_t& frames) {
 if(!p||n<14||n>32u*1024*1024||(memcmp(p,"GIF87a",6)&&memcmp(p,"GIF89a",6)))return false;
 auto le=[](const uint8_t* q){return int(q[0])|(int(q[1])<<8);};
 w=le(p+6);h=le(p+8);frames=0;
 if(!dimensions(w,h,2048))return false;
 size_t i=13;
 auto skip=[&](size_t bytes){if(bytes>n-i)return false;i+=bytes;return true;};
 auto table=[&](uint8_t f){return !(f&128)||skip(3u*(2u<<(f&7)));};
 auto blocks=[&](){while(i<n){unsigned z=p[i++];if(!z)return true;if(!skip(z))return false;}return false;};
 if(!table(p[10]))return false;
 while(i<n){
  unsigned tag=p[i++];
  if(tag==0x3b)return frames>0;
  if(tag==0x21){if(!skip(1)||!blocks())return false;continue;}
  if(tag!=0x2c||n-i<9)return false;
  int x=le(p+i),y=le(p+i+2),iw=le(p+i+4),ih=le(p+i+6);uint8_t flags=p[i+8];i+=9;
  if(iw<=0||ih<=0||x>w-iw||y>h-ih||!table(flags)||!skip(1)||!blocks())return false;
  if(++frames>256||size_t(w)*h*4*frames>32u*1024*1024)return false;
 }
 return false;
}
static std::atomic<size_t> gifBytes{0};
GifFrames::~GifFrames(){if(reserved)gifBytes.fetch_sub(reserved);}
bool decodeGif(const uint8_t* p,size_t n,bool flip,GifFrames& out){
 int w=0,h=0;size_t frames=0;if(out.reserved||!gifShape(p,n,w,h,frames))return false;
 size_t bytes=size_t(w)*h*4*frames,old=gifBytes.load();
 do{if(bytes>96u*1024*1024-old)return false;}while(!gifBytes.compare_exchange_weak(old,old+bytes));
 out.reserved=bytes;
 int x=0,y=0,z=0,c=0,*delays=nullptr;
 auto* pixels=stbi_load_gif_from_memory(p,int(n),&delays,&x,&y,&z,&c,4);
 if(!pixels||!delays||x!=w||y!=h||z!=int(frames)){
  stbi_image_free(pixels);stbi_image_free(delays);gifBytes.fetch_sub(out.reserved);out.reserved=0;return false;
 }
 out.width=w;out.height=h;out.pixels.resize(bytes);
 double end=0;const size_t stride=size_t(w)*h*4;
 std::vector<uint8_t> one;
 for(int i=0;i<z;++i){
  copyRgba(pixels+size_t(i)*stride,stride,w,h,flip,flip,one);
  memcpy(out.pixels.data()+size_t(i)*stride,one.data(),stride);
  end+=std::max(20,std::min(60000,delays[i]))/1000.0;out.ends.push_back(end);
 }
 stbi_image_free(pixels);stbi_image_free(delays);return true;
}
}
