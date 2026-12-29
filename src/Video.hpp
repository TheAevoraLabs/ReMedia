#pragma once
#include "Pixels.hpp"
#include <media/NdkMediaCodec.h>
#include <media/NdkMediaExtractor.h>
#include <EGL/egl.h>
#include <GLES/gl.h>
#include <cstdint>
namespace remedia {
class Video {
 AMediaExtractor* ex_=nullptr; AMediaCodec* codec_=nullptr;
 int fd_=-1; bool started_=false,inputEos_=false,pending_=false,eosAfter_=false,failed_=false;
 int64_t pendingPts_=0,firstPts_=0; double start_=0,lastPump_=0,lastSeen_=0;
 bool anchored_=false; YuvLayout layout_;
 std::vector<uint8_t> rgba_;
 bool readFormat(AMediaFormat*);
 void fail(const char*);
 bool restart();
public:
 int width=0,height=0; GLuint textureId=0; EGLContext context=EGL_NO_CONTEXT;
 // Ownership of a seekable FD is transferred on every path.
 static bool probeFd(int fd,int64_t bytes,int& width,int& height); // consumes FD, no codec
 bool openFd(int fd,int64_t bytes);
 bool healthy() const {return started_&&!failed_;}
 bool pump(double now); // produces at most one due frame, nonblocking codec IO.
 const std::vector<uint8_t>& frame() const {return rgba_;}
 ~Video();
 Video()=default; Video(const Video&)=delete; Video& operator=(const Video&)=delete;
};
double nowSeconds();
}
