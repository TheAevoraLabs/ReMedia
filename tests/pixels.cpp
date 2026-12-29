#include "../src/Pixels.hpp"
#include "../src/Png.hpp"
#include <cassert>
#include <fstream>
#include <iterator>
#include <iostream>
using namespace remedia;
int main(){
 std::vector<uint8_t> out;int w=0,h=0;
 std::ifstream f("tests/fixture.png",std::ios::binary);std::vector<uint8_t> png((std::istreambuf_iterator<char>(f)),{});
 assert(decodePng(png.data(),png.size(),false,out,w,h));assert(w==2&&h==2);
 assert((out==std::vector<uint8_t>{255,0,0,128,0,255,0,255,0,0,255,255,255,255,255,0}));
 assert(decodePng(png.data(),png.size(),true,out,w,h));
 assert((out==std::vector<uint8_t>{0,0,255,255,0,0,0,0,128,0,0,128,0,255,0,255}));
 assert(!decodePng(png.data(),7,true,out,w,h));assert(!decodePng(nullptr,0,true,out,w,h));
 YuvLayout l{2,2,4,4,1,1,Chroma::I420,false,false};
 std::vector<uint8_t> sample(24,128);
 sample[5]=16;sample[6]=235;sample[9]=81;sample[10]=145;
 assert(yuvToRgba(sample.data(),sample.size(),l,true,out));assert(out.size()==16);
 assert(out[8]==0&&out[9]==0&&out[10]==0&&out[11]==255);
 assert(out[12]==255&&out[13]==255&&out[14]==255&&out[15]==255);
 assert(!yuvToRgba(sample.data(),23,l,true,out));
 l.left=3;assert(!yuvToRgba(sample.data(),sample.size(),l,true,out));l.left=1;
 l.chroma=Chroma::NV12;assert(yuvToRgba(sample.data(),sample.size(),l,true,out));
 assert(out[8]==0&&out[12]==255);
 l.chroma=Chroma::NV21;assert(yuvToRgba(sample.data(),sample.size(),l,true,out));
 l.width=5000;assert(!yuvToRgba(sample.data(),sample.size(),l,true,out));
 l={2,2,2,2,0,0,Chroma::NV12,false,false};
 uint8_t red[]={81,81,81,81,90,240};assert(yuvToRgba(red,sizeof(red),l,false,out));assert(out[0]>=250&&out[1]<5&&out[2]<5&&out[3]==255);
 assert(!copyRgba(nullptr,0,2,2,false,false,out));
 std::cout<<"PNG straight/premultiplied/row flip, PNG rejection, padded/cropped planar+semiplanar, bounds/short buffer, RGB color tests: PASS\n";
}
