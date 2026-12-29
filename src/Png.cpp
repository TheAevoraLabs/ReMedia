#include "Png.hpp"
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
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
}
