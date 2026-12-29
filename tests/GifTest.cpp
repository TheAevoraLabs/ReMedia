#include "../src/Gif.hpp"
#include "../src/VersionGate.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
int main(int argc,char** argv){
 assert(argc==2);
 std::ifstream f(argv[1],std::ios::binary);
 std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)),{});
 remedia::GifFrames g;
 assert(remedia::decodeGif(data.data(),data.size(),true,g));
 assert(g.width==4&&g.height==4&&g.ends.size()==3);
 assert(g.frame()[0]==255&&g.frame()[1]==0&&g.frame()[2]==0&&g.frame()[3]==255);
 assert(!g.advance(0.06));assert(g.advance(0.05));
 assert(g.frame()[0]==0&&g.frame()[1]==255&&g.frame()[2]==0);
 assert(!g.advance(0.08));assert(g.advance(0.08));assert(g.frame()[2]==255);
 assert(g.advance(0.35));assert(g.index==0);
 remedia::GifFrames bad;
 assert(!remedia::decodeGif(data.data(),data.size()-1,true,bad));
 auto corrupt=data;corrupt[6]=255;corrupt[7]=255;
 assert(!remedia::decodeGif(corrupt.data(),corrupt.size(),true,bad));
 for(size_t i=0;i<data.size();++i){remedia::GifFrames x;assert(!remedia::decodeGif(data.data(),i,true,x));}
 assert(remedia::affected("ReCaver 1.4 build36 (absolute 4764, Swordigo baseline 1.4.13, 8c049c02)"));
 assert(remedia::affected("ReCaver 1.3 build35"));
 assert(remedia::affected("ReCaver 1.4.1 build36"));
 assert(!remedia::affected("ReCaver 1.5 build37"));assert(!remedia::affected("ReCaver 2.0 build1"));
 assert(!remedia::affected("ReCaver (build identity unavailable)"));assert(!remedia::affected(nullptr));
 std::cout<<"GIF: 3 composited frames, timed loop, truncated/oversized rejection; version gate PASS\n";
}
