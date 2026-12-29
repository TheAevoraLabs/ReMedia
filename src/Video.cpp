#include "Video.hpp"
#include <android/log.h>
#include <unistd.h>
#include <time.h>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <string>
namespace remedia {
double nowSeconds(){timespec ts{};clock_gettime(CLOCK_MONOTONIC,&ts);return ts.tv_sec+ts.tv_nsec*1e-9;}
static int param(AMediaFormat* f,const char* key,int fallback){int32_t v=0;return AMediaFormat_getInt32(f,key,&v)?v:fallback;}
void Video::fail(const char* what){if(!failed_)__android_log_print(ANDROID_LOG_WARN,"ReMedia","MP4 halted: %s",what);failed_=true;}
Video::~Video(){if(codec_){if(started_)AMediaCodec_stop(codec_);AMediaCodec_delete(codec_);}if(ex_)AMediaExtractor_delete(ex_);if(fd_>=0)close(fd_);}
bool Video::probeFd(int fd,int64_t bytes,int& w,int& h){
 w=h=0;
 if(fd<0)return false;
 bool ok=false;AMediaExtractor* ex=nullptr;
 if(bytes>0&&bytes<=128ll*1024*1024){
  ex=AMediaExtractor_new();
  if(ex&&AMediaExtractor_setDataSourceFd(ex,fd,0,bytes)==AMEDIA_OK){
   for(size_t t=0;t<AMediaExtractor_getTrackCount(ex);++t){
    AMediaFormat* fmt=AMediaExtractor_getTrackFormat(ex,t);const char* mime=nullptr;
    if(!fmt)continue;
    bool video=AMediaFormat_getString(fmt,AMEDIAFORMAT_KEY_MIME,&mime)&&mime&&!std::strncmp(mime,"video/",6);
    if(video){w=param(fmt,AMEDIAFORMAT_KEY_WIDTH,0);h=param(fmt,AMEDIAFORMAT_KEY_HEIGHT,0);}
    AMediaFormat_delete(fmt);
    if(video){ok=dimensions(w,h,kMaxVideo)&&size_t(w)*h<=1920u*1080u;break;}
   }
  }
 }
 if(ex)AMediaExtractor_delete(ex);close(fd);return ok;
}
bool Video::openFd(int fd,int64_t bytes) {
 fd_=fd;if(fd<0||bytes<=0||bytes>128ll*1024*1024)return false;
 ex_=AMediaExtractor_new();if(!ex_||AMediaExtractor_setDataSourceFd(ex_,fd,0,bytes)!=AMEDIA_OK)return false;
 AMediaFormat* fmt=nullptr;const char* mime=nullptr;size_t track=0;
 for(;track<AMediaExtractor_getTrackCount(ex_);++track){
  fmt=AMediaExtractor_getTrackFormat(ex_,track);
  if(fmt&&AMediaFormat_getString(fmt,AMEDIAFORMAT_KEY_MIME,&mime)&&mime&&!std::strncmp(mime,"video/",6))break;
  if(fmt)AMediaFormat_delete(fmt);fmt=nullptr;
 }
 if(!fmt)return false;
 width=param(fmt,AMEDIAFORMAT_KEY_WIDTH,0);height=param(fmt,AMEDIAFORMAT_KEY_HEIGHT,0);
 if(!dimensions(width,height,kMaxVideo)||size_t(width)*height>1920u*1080u||
    AMediaExtractor_selectTrack(ex_,track)!=AMEDIA_OK){AMediaFormat_delete(fmt);return false;}
 layout_.width=width;layout_.height=height;layout_.stride=width;layout_.slice=height;
 // Request ordinary byte-buffer YUV420, not private surface/opaque formats.
 const std::string mimeType(mime);
 const bool avc=mimeType=="video/avc";
 // Software AVC is preferred for reliable linear YUV buffers; hardware
 // output often uses undocumented tiled formats. No audio decoder is opened.
 for(int backend=avc?0:2;backend<3&&!started_;++backend){
  for(int color:{19,21}){
   codec_=backend==0?AMediaCodec_createCodecByName("c2.android.avc.decoder"):
          backend==1?AMediaCodec_createCodecByName("OMX.google.h264.decoder"):
                     AMediaCodec_createDecoderByType(mimeType.c_str());
   if(!codec_)break;
   AMediaFormat_setInt32(fmt,AMEDIAFORMAT_KEY_COLOR_FORMAT,color);
   if(AMediaCodec_configure(codec_,fmt,nullptr,nullptr,0)==AMEDIA_OK&&AMediaCodec_start(codec_)==AMEDIA_OK){
    started_=true;layout_.chroma=color==19?Chroma::I420:Chroma::NV12;break;}
   AMediaCodec_delete(codec_);codec_=nullptr;
  }
 }
 AMediaFormat_delete(fmt);
 if(!started_)return false;
 rgba_.assign(size_t(width)*height*4,0);for(size_t i=3;i<rgba_.size();i+=4)rgba_[i]=255;
 return true;
}
bool Video::readFormat(AMediaFormat* f){
 int codedWidth=param(f,AMEDIAFORMAT_KEY_WIDTH,width),codedHeight=param(f,AMEDIAFORMAT_KEY_HEIGHT,height);
 int left=param(f,"crop-left",0),top=param(f,"crop-top",0);
 int right=param(f,"crop-right",codedWidth-1),bottom=param(f,"crop-bottom",codedHeight-1);
 int stride=param(f,AMEDIAFORMAT_KEY_STRIDE,codedWidth),slice=param(f,"slice-height",codedHeight);
 if(slice==0)slice=codedHeight;if(stride==0)stride=codedWidth;
 int color=param(f,AMEDIAFORMAT_KEY_COLOR_FORMAT,0);
 if(right<left||bottom<top||left<0||top<0||right>=codedWidth||bottom>=codedHeight||
    right-left+1!=width||bottom-top+1!=height||stride<right+1||slice<bottom+1||
    stride>4096||slice>4096)return false;
 if(color==19)layout_.chroma=Chroma::I420;
 else if(color==21)layout_.chroma=Chroma::NV12;
 else return false;
 layout_.stride=stride;layout_.slice=slice;layout_.left=left;layout_.top=top;
 layout_.full=param(f,"color-range",2)==1;layout_.bt709=param(f,"color-standard",2)==1;
 return true;
}
bool Video::restart(){
 if(AMediaExtractor_seekTo(ex_,0,AMEDIAEXTRACTOR_SEEK_CLOSEST_SYNC)!=AMEDIA_OK||
    AMediaCodec_flush(codec_)!=AMEDIA_OK){fail("loop seek/flush");return false;}
 inputEos_=false;eosAfter_=false;anchored_=false;return true;
}
bool Video::pump(double now) {
 if(!started_||failed_)return false;
 if(lastSeen_>0&&now-lastSeen_>.3&&anchored_)start_+=now-lastSeen_;
 lastSeen_=now;
 if(pending_){
  if(anchored_&&now-start_+0.002<double(pendingPts_-firstPts_)/1e6)return false;
  pending_=false;return true;
 }
 if(eosAfter_&&!restart())return false;
 if(now-lastPump_<.004)return false;lastPump_=now;
 // Keep the input pipeline going even when no output is available.
 for(int i=0;i<3&&!inputEos_;++i){
  ssize_t idx=AMediaCodec_dequeueInputBuffer(codec_,0);if(idx<0)break;
  size_t cap=0;uint8_t* b=AMediaCodec_getInputBuffer(codec_,size_t(idx),&cap);
  if(!b||!cap){fail("invalid input buffer");return false;}
  ssize_t n=AMediaExtractor_readSampleData(ex_,b,cap);
  if(n<0){if(AMediaCodec_queueInputBuffer(codec_,size_t(idx),0,0,0,AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM)!=AMEDIA_OK)fail("queue EOS");inputEos_=true;break;}
  if(size_t(n)>cap){fail("oversized sample");return false;}
  int64_t pts=AMediaExtractor_getSampleTime(ex_);
  if(pts<0||AMediaCodec_queueInputBuffer(codec_,size_t(idx),0,size_t(n),pts,0)!=AMEDIA_OK){fail("queue sample");return false;}
  AMediaExtractor_advance(ex_);
 }
 for(int i=0;i<3;++i){
  AMediaCodecBufferInfo info{};ssize_t idx=AMediaCodec_dequeueOutputBuffer(codec_,&info,0);
  if(idx==AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED){
   AMediaFormat* f=AMediaCodec_getOutputFormat(codec_);bool ok=f&&readFormat(f);if(f)AMediaFormat_delete(f);
   if(!ok){fail("unsupported decoder output format/crop");return false;}continue;
  }
  if(idx<0)break;
  size_t cap=0;uint8_t* b=AMediaCodec_getOutputBuffer(codec_,size_t(idx),&cap);
  const bool eos=(info.flags&AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM)!=0;
  bool have=false;
  if(info.size>0&&!(info.flags&AMEDIACODEC_BUFFER_FLAG_CODEC_CONFIG)){
   if(b&&info.offset>=0&&size_t(info.offset)<=cap&&size_t(info.size)<=cap-size_t(info.offset))
    have=yuvToRgba(b+info.offset,size_t(info.size),layout_,true,rgba_);
   if(!have)fail("short/unsupported YUV output");
  }
  AMediaCodec_releaseOutputBuffer(codec_,size_t(idx),false);
  if(failed_)return false;
  if(eos)eosAfter_=true;
  if(have){
   if(!anchored_){firstPts_=info.presentationTimeUs;start_=now;anchored_=true;__android_log_print(ANDROID_LOG_INFO,"ReMedia","Decoded MP4 first frame/loop %dx%d",width,height);}
   pendingPts_=info.presentationTimeUs;
   if(now-start_+0.002>=double(pendingPts_-firstPts_)/1e6)return true;
   pending_=true;return false;
  }
  if(eos)break;
 }
 return false;
}
}
