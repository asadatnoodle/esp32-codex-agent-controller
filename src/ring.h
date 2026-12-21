#pragma once
#include "eyes.h"
#ifdef __wasm__
extern "C" float cosf(float);
#else
#include <math.h>
#endif

namespace dial {
// This table is compiled for the ESP32 and the SwiftUI bridge. IDs are
// persisted by the Mac and sent over USB. Append new entries, never reorder.
constexpr uint32_t faceColors[]={0x000000,0x212429,0x10223e,0x321933,0x082a25,0x391916};
constexpr unsigned faceCount=sizeof(faceColors)/sizeof(faceColors[0]);
constexpr uint32_t ringColors[]={0,0xbe97ff,0x5db7ff,0xff8e19,0xff6857,0x90ffb2,0xb8cadd};
static_assert(sizeof(ringColors)/sizeof(ringColors[0])==eyes::Count,"Missing ring");
struct AttentionRing {
  eyes::Phase phase=eyes::Welcome;
  uint32_t phaseAt=0, color=0;
  float core=0;
  static float smooth(float x){
    return x<0?0:x>1?1:x*x*(3-2*x);
  }
  static float wave(uint32_t t,uint32_t cycle,float low){
    return low+(1-low)*(.5f-.5f*cosf((t%cycle)*(6.2831853f/cycle)));
  }
  static constexpr uint32_t period=3800;
  uint32_t previewAt=0,started=0,changed=0;
  bool preview=false;
  int level=0,brightness=0;
  float previous=0,gain=0;

  void startPreview(uint32_t now){
    preview=true;previewAt=now;
  }
  void advance(uint32_t now,int waiting,bool motion=true,eyes::Phase state=eyes::Welcome){
    // Real requests always take priority over a visual preview.
    const uint32_t elapsed=now-previewAt;
    if(waiting || elapsed>=3*period)preview=false;
    int target=preview?1+int(elapsed/period):(waiting>3?3:waiting);
    if(target!=level){
      if(!level)started=now;
      changed=now;previous=gain;level=target;
    }
    const float peaks[]={0,0.56f,0.78f,1};
    const float ramp=level?350.f:550.f;
    float t=motion?(now-changed)/ramp:1.f;
    gain=t>=1?peaks[level]:previous+(peaks[level]-previous)*t*t*(3-2*t);
    // Keep pulse timing continuous across changes in queue depth.
    // A real request takes priority. Let its amber glow fade when dismissed.
    auto next=(level || (gain>0 && state==eyes::Welcome))?eyes::Review:state;
    if(next!=phase){phase=next;phaseAt=now;}
    uint32_t ms=now-phaseAt;
    color=ringColors[phase];
    float light=0;
    switch(phase){
      case eyes::Curious: light=motion?.55f*wave(ms+900,5100,.32f):.55f;break;
      case eyes::Focused: light=motion?.68f*wave(ms+600,3100,.44f):.68f;break;
      case eyes::Review: light=gain*(motion?wave(now-started,period,.36f):1);break;
      case eyes::Concerned:{
        auto x=ms%3800;
        float pulse=x<1550?sinf(x*3.14159265f/775):0;
        light=motion?.9f*(.16f+.84f*pulse*pulse):.9f;
        break;
      }
      case eyes::Happy: light=.94f*smooth(ms/670.f)*(1-smooth((float(ms)-920)/2200));break;
      case eyes::Rest: light=.60f*smooth(ms/330.f)*(1-smooth((float(ms)-400)/1850));break;
      default: break;
    }
    brightness=int(255*light+.5f);
    // Keep a legible core at the trough, with most of the motion in the
    // inner glow. One-shot reactions and dismissed requests fade completely.
    const float floor=phase==eyes::Concerned?.80f:.72f;
    core=floor+(1-floor)*light;
    if(phase==eyes::Happy || phase==eyes::Rest || (phase==eyes::Review && !level))
      core*=smooth(light/.32f);
    if(!brightness)core=0;
  }

  template<class Surface> void paint(Surface &fb,uint16_t base=0)const{
    if(!brightness)return;
    const int red=(color>>16)&255, green=(color>>8)&255, blue=color&255;
    const int br=(base>>11)&31,bg=(base>>5)&63,bb=base&31;
    // Mirror an octant around the half-pixel center. The bright core spans
    // radii 115 to 118, with a soft falloff inward and a gap to the bezel.
    for(int x=0;x<=84;x++){
      for(int y=118;y>=x;--y){
        float r2=(x+.5f)*(x+.5f)+(y+.5f)*(y+.5f);
        if(r2>=118.5f*118.5f)continue;
        if(r2<105*105)break;
        float coverage;
        if(r2<114.5f*114.5f){
          float halo=(r2-105*105)/(114.5f*114.5f-105*105);
          coverage=.22f*halo*halo;
        }else if(r2<115.5f*115.5f)coverage=.22f+.78f*(r2-114.5f*114.5f)/230.f;
        else if(r2<=117.5f*117.5f)coverage=1;
        else coverage=(118.5f*118.5f-r2)/236.f;
        // Distribute RGB565 rounding across neighbors. A fixed pattern keeps
        // the slow brightness ramp smooth without temporal flicker.
        const int bias=(x*73+y*151)&255;
        float alpha=coverage*core;
        if(r2<114.5f*114.5f)alpha=coverage*(brightness/122.f);
        int k=int(255*alpha+.5f);
        auto channel=[&](int value,int under,int maximum){
          return ((value*maximum*k/255)+under*(255-k)+bias)/256;
        };
        const uint16_t c=(channel(red,br,31)<<11)|(channel(green,bg,63)<<5)|channel(blue,bb,31);
        if(!c)continue;
        for(int side=0;side<2;++side){
          int a=side?119-x:120+x, b=side?119-y:120+y;
          fb.drawPixel(a,b,c);fb.drawPixel(239-a,b,c);
          fb.drawPixel(b,a,c);fb.drawPixel(b,239-a,c);
        }
      }
    }
  }
};
}
