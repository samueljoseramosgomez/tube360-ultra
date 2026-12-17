#pragma once
#include <algorithm>
#include <array>
#include "quality_label.hpp"
#include <cstring>

namespace playback {
enum Mode { AUTO, FAST, DETAIL, FIXED480, FIXED360, FIXED240, FIXED144, COUNT };
inline bool manual(int mode){return mode>=FIXED480 && mode<COUNT;}
inline int fixedHeight(int mode){return mode==FIXED480?480:mode==FIXED360?360:mode==FIXED240?240:mode==FIXED144?144:0;}
inline int ceiling(int mode) { return manual(mode)?fixedHeight(mode):mode == FAST ? 720 : 1080; }
// Teto da fonte no Automático em framebuffer SD (480i/480p/576): 720p/1080p seriam reduzidos para 640x480 e cada troca de degrau
// reabre o vídeo (imagem parada, áudio seguindo). Perfis e alturas escolhidos pela pessoa não mudam; saída desconhecida (0) não limita.
// (Revive360 0.4.1, #79)
constexpr int sourceCeiling(int quality,int mode,int outputHeight) {
  return mode==AUTO && outputHeight>0 && outputHeight<=576 ? std::min(quality,480) : quality;
}
// Fonte dentro do teto pelo lado menor: o Short 480x854 é 480p como o 854x480. Pela altura o Short caía para 240x426 na saída SD.
constexpr bool withinCeiling(int width,int height,int ceiling) {
  return (width>0 && height>0 ? std::min(width,height) : height)<=ceiling;
}
// Orden del Automático: 1080p30, 720p60, 720p30, 480p... En 1080p gana la de 30 fps o menos; por debajo de 1080p,
// la de más fps que traiga el vídeo. (1080p60 no entra en la lista: lo descarta el cliente.)
inline bool preferFps(int mode,int width,int height,double candidate,double best) {
  if (mode!=FAST && !(mode==AUTO && labelHeight(width,height)<1080) && (candidate<=30.1)!=(best<=30.1)) return candidate<=30.1;
  return candidate>best;
}
inline int rate(int mode) { return mode == DETAIL || manual(mode) ? 30 : 60; }
inline const char* modeName(int mode){static const char* names[]={"auto","720p60","1080p30","480p","360p","240p","144p"};return mode>=0 && mode<COUNT?names[mode]:names[AUTO];}
inline int modeFromName(const char* name){for(int i=0;i<COUNT;++i)if(!std::strcmp(name,modeName(i)))return i;return AUTO;}
inline unsigned offeredMode(int height,double fps,int width=0){
  unsigned out=1u<<AUTO;
  if(labelHeight(width,height)==720 && fps>30.1)out|=1u<<FAST;
  if(labelHeight(width,height)==1080 && fps>0 && fps<=30.1)out|=1u<<DETAIL;
  for(int i=FIXED480;i<COUNT;++i)if(fixedHeight(i)==height)out|=1u<<i;
  return out;
}
struct QualityChoices {
  std::array<int,COUNT> modes{};int count=0;
  explicit QualityChoices(unsigned mask=(1u<<COUNT)-1){assign(mask);}
  void assign(unsigned mask){count=0;mask|=1u<<AUTO;for(int i=0;i<COUNT;++i)if(mask&(1u<<i))modes[count++]=i;}
  int index(int mode)const{for(int i=0;i<count;++i)if(modes[i]==mode)return i;return 0;}
  int cycle(int mode,int direction)const{return modes[(index(mode)+direction+count)%count];}
};
}
