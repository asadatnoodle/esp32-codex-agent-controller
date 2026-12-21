#pragma once
#include <stdint.h>
#ifdef __wasm__
extern "C" float cosf(float);
#else
#include <math.h>
#endif

namespace dial {
struct AttentionRing {
  static constexpr uint32_t period=3800;
  uint32_t previewAt=0,started=0,changed=0;
  bool preview=false;
  int level=0,brightness=0;
  float previous=0,gain=0;

  void startPreview(uint32_t now){
    preview=true;previewAt=now;
  }
  void advance(uint32_t now,int waiting,bool motion=true){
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
    const float wave=motion?.68f-.32f*cosf(((now-started)%period)*(6.2831853f/period)):1.f;
    brightness=int(255*gain*wave+.5f);
  }

  template<class Surface> void paint(Surface &fb)const{
    if(!brightness)return;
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
        const int light=int(brightness*coverage+.5f);
        const uint16_t c=(((light*31+bias)/256)<<11) |
                         (((light*35+bias)/256)<<5) | ((light*3+bias)/256);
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
