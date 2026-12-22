#pragma once
#include <stdint.h>
#ifdef __wasm__
extern "C" float sinf(float);
extern "C" float cosf(float);
#else
#include <math.h>
#endif

// Bloub, copyright 2026 Jérémy Perret, MIT. See licenses/bloub-MIT.txt.
// The seven poses used by Noodle Duo's AgentCharacter (48d34f3c9).
namespace dial {
namespace eyes {
enum Phase { Welcome, Curious, Focused, Review, Concerned, Happy, Rest, Count };
struct Eye { float w,h,tilt,open; };
struct Pose { float yaw,pitch,roll,split; Eye eye[2]; };
constexpr Pose poses[]={
  {4,5,-4,16,{{.21f,.44f,0,1},{.21f,.44f,0,1}}},
  {16,-9,-15,16.5f,{{.24f,.46f,-8,1},{.20f,.38f,-8,1}}},
  {28.49f,28.62f,-13,15.46f,{{.186f,.412f,0,1},{.186f,.412f,0,1}}},
  {3,-3,0,19,{{.45f,.47f,0,1},{.45f,.47f,0,1}}},
  {-14,3,8,16.5f,{{.20f,.44f,-18,1},{.28f,.17f,14,1}}},
  {5,9,0,17,{{.27f,.17f,14,1},{.27f,.17f,-14,1}}},
  {6,-9,-3,16,{{.20f,.42f,0,.42f},{.20f,.42f,0,.42f}}}
};
static_assert(sizeof(poses)/sizeof(Pose)==Count,"Missing eye pose");
inline float mix(float a,float b,float t){return a+(b-a)*t;}
inline Pose blend(const Pose &a,const Pose &b,float t){
  Pose out={mix(a.yaw,b.yaw,t),mix(a.pitch,b.pitch,t),mix(a.roll,b.roll,t),mix(a.split,b.split,t),{}};
  for(int i=0;i<2;i++){
    const Eye &l=a.eye[i],&r=b.eye[i];
    out.eye[i]={mix(l.w,r.w,t),mix(l.h,r.h,t),mix(l.tilt,r.tilt,t),mix(l.open,r.open,t)};
  }
  return out;
}
inline float noise(float t,float period,float seed){
  float p=t*6.2831853f/period;
  return .55f*sinf(p+seed)+.3f*sinf(2*p+seed*1.7f+1.1f)+.15f*sinf(3*p+seed*2.3f+2.4f);
}
struct Vec {float x,y;};
inline void rotate(Vec &u,Vec &v,float degrees){
  float c=cosf(degrees*.017453293f),s=sinf(degrees*.017453293f);
  Vec tmp={u.x*c+v.x*s,u.y*c+v.y*s};
  v={v.x*c-u.x*s,v.y*c-u.y*s};u=tmp;
}
inline float mag(float v){return v<0?-v:v;}

// Project a rounded capsule in each eye's local tangent plane. Inverse mapping
// keeps the lid squeeze vertical on the panel, even when the head is tilted.
template<class Surface>
void paint(Surface &fb,const Pose &p,float lid,int yOffset=0,uint16_t base=0,uint16_t ink=0xffff){
  Vec forward={0,0}, right={1,0}, down={0,1};
  rotate(forward,right,p.yaw);rotate(down,forward,p.pitch);rotate(right,down,p.roll);
  constexpr float scale=120.f/1.02f;
  for(int i=0;i<2;i++){
    Eye eye=p.eye[i];
    Vec normal=forward,u=right,v=down;
    rotate(normal,u,i?p.split:-p.split);rotate(u,v,eye.tilt);
    float k=.06f+.94f*(lid<eye.open?lid:eye.open);
    u.y*=k;v.y*=k;
    float inv=1.f/(u.x*v.y-u.y*v.x);
    float cx=120+normal.x*scale, cy=120+yOffset+normal.y*scale;
    float w=eye.w*scale*.5f,h=eye.h*scale*.5f,r=w<h?w:h;
    float bx=mag(u.x)*w+mag(v.x)*h+1, by=mag(u.y)*w+mag(v.y)*h+1;
    for(int y=int(cy-by);y<=int(cy+by);++y){
      for(int x=int(cx-bx);x<=int(cx+bx);++x){
        float dx=x+.5f-cx,dy=y+.5f-cy;
        float sx=mag((v.y*dx-v.x*dy)*inv)-(w-r);
        float sy=mag((u.x*dy-u.y*dx)*inv)-(h-r);
        if(sx<0)sx=0;
        if(sy<0)sy=0;
        float coverage=.5f+(r*r-sx*sx-sy*sy)*k/(2*r);
        if(coverage<=0)continue;
        fb.drawPixel(x,y,coverage>=1?ink:fb.alphaBlend(int(coverage*255),ink,base));
      }
    }
  }
}
struct Animator {
  Pose start=poses[Welcome], current=poses[Welcome];
  Phase phase=Welcome;
  uint32_t changed=0,clock=0,nextBlink=1400,seed=0x5eed;
  bool twice=false;
  float lid=1;
  float randomUnit(){
    uint32_t a=(seed+=0x6d2b79f5u),t=(a^(a>>15))*(1u|a);
    t=(t+(t^(t>>7))*(61u|t))^t;
    return (t^(t>>14))/4294967296.f;
  }
  void advance(Phase target,uint32_t now,uint32_t dt,bool motion=true){
    if(target!=phase){start=current;changed=now;phase=target;}
    bool moving=motion && phase!=Review && phase!=Concerned && phase!=Rest;
    float t=now-changed<280 && moving ? (now-changed)/280.f:1.f;
    current=blend(start,poses[phase],1-(1-t)*(1-t)*(1-t));
    lid=1;
    if(!moving)return;
    clock+=dt;
    if(clock>=900000){clock=0;seed=0x5eed;nextBlink=1400;twice=false;}
    if(clock>=nextBlink+180){
      if(twice){nextBlink+=240;twice=false;}
      else {nextBlink+=1900+uint32_t(randomUnit()*2700);twice=randomUnit()<.18f;}
    }
    if(clock>=nextBlink && clock<nextBlink+180){
      float b=(clock-nextBlink)/180.f;
      lid=b<.45f?1-b/.45f:(b-.45f)/.55f;
    }
    float s=clock*.001f;
    current.yaw+=.65f*(noise(s,11.3f,.4f)*5.5f+noise(s,3.7f,2.1f)*1.6f);
    current.pitch+=.65f*(noise(s,9.1f,1.3f)*4.2f+noise(s,4.3f,.7f)*1.3f);
    current.roll+=.65f*noise(s,13.7f,3.2f)*2.2f;
  }
};
}
}
