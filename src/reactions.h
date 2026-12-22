#pragma once
#include <stdlib.h>
#include "eyes.h"

namespace dial {
struct Axes {
  float x,y,z;
  float squared()const{return x*x+y*y+z*z;}
  Axes operator-(Axes v)const{return {x-v.x,y-v.y,z-v.z};}
  void follow(Axes v,float k){x+=(v.x-x)*k;y+=(v.y-y)*k;z+=(v.z-z)*k;}
};

// A single continuous horizontal rub. Count direction changes only after
// leaving the previous extreme by a finger-width. A swipe has no reversal.
struct Stroke {
  int extreme=0,dir=0,startY=0,turns=0;
  bool tracking=false;
  void begin(int x,int y){extreme=x;startY=y;turns=dir=0;tracking=true;}
  bool move(int x,int y,uint32_t elapsed){
    if(!tracking)return false;
    if(elapsed>2600 || abs(y-startY)>52){tracking=false;return false;}
    int dx=x-extreme;
    if(!dir){
      if(abs(dx)>=23){dir=dx>0?1:-1;extreme=x;}
    }else if(dx*dir>0)extreme=x;
    else if(dx*dir<=-28){
      ++turns;dir=-dir;extreme=x;
    }
    if(turns<2 || elapsed<230)return false;
    tracking=false;return true;
  }
};

struct Reactions {
  enum Mood {Normal,Wake,Dizzy,Grumpy,Love,Land};
  static constexpr uint32_t restAfter=15000;
  Mood mood=Normal;
  Axes gravity{},peak{},desk{};
  bool ready=false,carried=false,rubbing=false,fromDesk=false;
  uint32_t activeAt=0,started=0,lastSample=0,peakAt=0,movingMs=0,restingMs=0;
  int peaks=0,petX=120;
  float lean=0,nod=0,leanSpeed=0,nodSpeed=0;
  static float limit(float v,float bound){return v>bound?bound:v<-bound?-bound:v;}
  static float smooth(float t){return t<=0?0:t>=1?1:t*t*(3-2*t);}
  static float window(float ms,float enter,float hold,float end){
    return smooth(ms/enter)*(1-smooth((ms-hold)/(end-hold)));
  }
  void react(Mood next,uint32_t now){
    mood=next;activeAt=started=now;rubbing=false;
  }
  bool sleepy(uint32_t now)const{return ready && now-activeAt>=restAfter;}
  float sleepAmount(uint32_t now)const{
    return sleepy(now)?smooth((now-activeAt-restAfter)/1400.f):0;
  }
  void alert(uint32_t now){
    react(Normal,now);peaks=0;
  }
  void tick(uint32_t now){
    const uint32_t duration[]={0,1180,1450,2100,2370,480};
    if(mood!=Normal && now-started>=duration[mood])mood=Normal;
  }
  static void spring(float &position,float &speed,float goal,float dt){
    speed+=((goal-position)*235.f-16.f*speed)*dt;
    position+=speed*dt;
  }
  void sample(uint32_t now,Axes a,Axes g,bool touched){
    uint32_t ms=now-lastSample;lastSample=now;
    if(!ready || ms>250){
      if(a.squared()<.25f || a.squared()>2.25f){ready=false;return;}
      if(!ready)desk=a;
      gravity=a;ready=true;activeAt=now;carried=false;movingMs=restingMs=0;peaks=0;
      lean=nod=leanSpeed=nodSpeed=0;
      return;
    }
    if(ms>40)ms=40;
    const float dt=ms*.001f;
    const Axes delta=a-gravity;
    const float energy=delta.squared(),spin=g.squared();
    const bool atRestAngle=(gravity-desk).squared()<.045f || eyes::mag(gravity.z)>.88f;
    // Follow gravity slowly during impulses so opposing shakes stay visible.
    gravity.follow(a,dt/((energy>.18f?.34f:.115f)+dt));
    const bool moving=energy>.0064f || spin>14*14;
    if(moving){
      if(!movingMs)fromDesk=atRestAngle;
      movingMs+=ms;restingMs=0;
      if(movingMs>=45){
        if(!carried && !touched && mood==Normal && (sleepy(now)||(fromDesk && now-activeAt>900)))react(Wake,now);
        carried=true;activeAt=now;
      }
    }else{
      restingMs+=ms;
      if(restingMs>60)movingMs=0;
      if(restingMs>105 && carried){
        if(!touched && mood==Normal && atRestAngle)react(Land,now);
        carried=false;
      }
      // Let an angled stand become neutral after a long pause. Never
      // continuously recalibrate while the user is actively tilting it.
      if(restingMs>restAfter)desk.follow(gravity,dt/(.6f+dt));
    }
    // Suppress tap shocks and isolated impacts. Each additional peak must
    // be substantially opposite the preceding impulse, on any axis.
    if(touched || now-peakAt>440)peaks=0;
    if(!touched && energy>.14f && (!peaks || now-peakAt>70)){
      float dot=peak.x*delta.x+peak.y*delta.y+peak.z*delta.z;
      if(!peaks || (dot<0 && dot*dot>.26f*peak.squared()*energy)){
        peak=delta;peakAt=now;++peaks;
        if(peaks==3 && mood!=Grumpy && mood!=Love)react(Dizzy,now);
        if(peaks>=7 && mood!=Love){react(Grumpy,now);peaks=0;}
      }
    }
    // Gravity and angular velocity drive bounded, damped counter-motion.
    spring(lean,leanSpeed,limit((desk.x-gravity.x)*22.f-g.z*.047f,16),dt);
    spring(nod,nodSpeed,limit((gravity.y-desk.y)*9.f-g.x*.032f,9),dt);
  }
  // The expression is composed after the Codex pose. Never change the
  // roster, request state, ring color or the animator's next transition.
  struct Frame {
    eyes::Pose pose;
    float lid,alpha,anger,heart;
  };
  Frame pose(uint32_t now,const eyes::Animator &animator)const{
    Frame out{animator.current,animator.lid,1,0,0};
    auto &p=out.pose;
    const float t=now-started;
    const float sleep=sleepAmount(now);
    if(rubbing){
      p=eyes::poses[eyes::Welcome];
      p.yaw=(petX-120)*.12f;p.pitch=11;p.roll=p.yaw*.55f;
      out.lid=.3f;
    }else if(sleep>0){
      p=eyes::blend(p,eyes::poses[eyes::Welcome],sleep);
      out.lid=eyes::mix(out.lid,.09f,sleep);
      p.pitch-=10*sleep;
      for(auto &e:p.eye)e.w+=.09f*sleep;
      out.alpha=1-smooth((now-activeAt-restAfter-1400.f)/480.f);
    }else if(mood==Love){
      out.heart=window(t,220,1960,2370);
      out.alpha=1-out.heart;
      out.lid*=1-.76f*out.heart;
    }else if(mood==Grumpy){
      out.anger=window(t,200,1530,2100);
      eyes::Pose scowl={2*sinf(t*.027f)*(1-smooth(t/760)),2,0,18,
                         {{.36f,.185f,26,1},{.36f,.185f,-26,1}}};
      p=eyes::blend(p,scowl,out.anger);
      out.lid=eyes::mix(out.lid,1,out.anger);
    }else if(mood==Dizzy){
      float f=window(t,140,450,1450),w=t*.013f;
      eyes::Pose wobble={17*sinf(w),10*cosf(w),20*sinf(w+.8f),17,
                          {{.25f,.31f,-15,1},{.25f,.52f,15,1}}};
      p=eyes::blend(p,wobble,f);
      out.lid=eyes::mix(out.lid,1,f);
    }else if(mood==Wake){
      float f=window(t,130,730,1180);
      eyes::Pose surprised={0,10,-3,17.5f,{{.295f,.525f,0,1},{.295f,.525f,0,1}}};
      p=eyes::blend(p,surprised,f);
      out.lid=eyes::mix(out.lid,1-.96f*window(t-405,84,86,178),f)*smooth(t/140);
    }else if(mood==Land){
      float f=window(t,62,82,245),rebound=window(t-130,100,120,350);
      p.pitch+=4*rebound-9*f;
      for(auto &e:p.eye){e.w+=.055f*f;e.h*=1-.55f*f+.14f*rebound;}
    }
    const float amount=(1-sleep)*(1-out.anger)*(1-out.heart);
    p.roll+=limit(lean,16)*amount;
    p.yaw=limit(p.yaw+limit(lean,16)*.72f*amount,39);
    p.pitch=limit(p.pitch+limit(nod,9)*amount,36);
    return out;
  }

  template<class Surface>
  void paint(Surface &fb,uint32_t now,const eyes::Animator &animator,uint16_t base)const{
    const Frame f=pose(now,animator);
    if(f.alpha>0){
      const uint16_t red=0xfa29;
      uint16_t ink=f.anger>0?fb.alphaBlend(int(255*f.anger),red,0xffff):0xffff;
      if(f.alpha<1)ink=fb.alphaBlend(int(f.alpha*255),ink,base);
      eyes::paint(fb,f.pose,f.lid,0,base,ink);
    }
    if(f.heart<=0)return;
    // A paired beat, a pause, then another pair. Two rounded lobes join
    // the triangular tip tangentially, with one pixel of edge coverage.
    float ms=(now-started)%940;
    float beat=window(ms-80,130,140,280)+.54f*window(ms-310,110,120,260);
    float r=11.3f*(.55f+.45f*f.heart)*(1+.16f*beat);
    for(int y=-30;y<=30;++y)for(int x=-29;x<=29;++x){
      float u=eyes::mag(x+.5f),v=y+.5f+.58f*r;
      float dist=v>0 && v>u-r ? (u+v)*.70710678f-1.70710678f*r
                       : sqrtf((u-r)*(u-r)+v*v)-r;
      float coverage=.5f-dist;
      if(coverage<=0)continue;
      int a=int(255*f.heart*(coverage>1?1:coverage));
      uint16_t ink=fb.alphaBlend(a,0xfbb3,base);
      fb.drawPixel(82+x,120+y,ink);fb.drawPixel(158+x,120+y,ink);
    }
  }
};
}
