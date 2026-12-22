#include "../src/dial.h"
#include "../src/ring.h"
#include "../src/reactions.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
using namespace dial;

using layout::Frame;

// Check the outermost point of the rounded corner, not the bounding box.
// Circle buttons use the full radius. TFT pills use a 1 px smaller radius.
static void checkControl(const Dial &d,Frame f,Dial::Control code) {
  const int r=f.h/2-(f.w==f.h?0:1);
  const int dx=std::abs(f.x-layout::center)+f.w/2-r;
  const int dy=std::abs(f.y-layout::center)+f.h/2-r;
  const int limit=layout::safeRadius-r;
  assert(dx*dx+dy*dy<=limit*limit);
  // Every painted point must reach the intended action, even next to a neighbor.
  for(int y=f.y-f.h/2;y<f.y+f.h/2;++y)for(int x=f.x-f.w/2;x<f.x+f.w/2;++x){
    int ax=std::abs(2*(x-f.x)+1)-(f.w-2*r);
    int ay=std::abs(2*(y-f.y)+1)-(f.h-2*r);
    if(ax<0)ax=0;
    if(ay<0)ay=0;
    if(ax*ax+ay*ay<=4*r*r)assert(d.target(x,y)==code);
  }
}

struct EyePixels {
  int count=0;
  uint16_t alphaBlend(int a,uint16_t,uint16_t){return a;}
  void drawPixel(int x,int y,uint16_t){
    assert((x-120)*(x-120)+(y-120)*(y-120)<120*120);
    ++count;
  }
};

static void checkEyes(){
  eyes::Animator a;
  bool blinked=false;
  uint32_t now=0;
  for(int i=0;i<eyes::Count;i++){
    auto phase=eyes::Phase(i);
    for(int f=0;f<75;f++){
      now+=34;
      a.advance(phase,now,34);
      EyePixels fb;
      eyes::paint(fb,a.current,a.lid);
      assert(fb.count>0);
      if(phase==eyes::Welcome && a.lid<.3f)blinked=true;
      if(phase==eyes::Review || phase==eyes::Concerned || phase==eyes::Rest){
        assert(a.lid==1 && a.current.yaw==eyes::poses[i].yaw);
      }
    }
  }
  assert(blinked);
}

struct RingPixels {
  uint16_t pixels[240][240]={};
  void drawPixel(int x,int y,uint16_t c){
    assert(x>=0 && x<240 && y>=0 && y<240);
    float r2=(x-119.5f)*(x-119.5f)+(y-119.5f)*(y-119.5f);
    assert(r2>=105*105 && r2<119*119);
    pixels[y][x]=c;
  }
};
static void checkRing(){
  AttentionRing ring;
  ring.advance(0,0);assert(!ring.brightness);
  int last=0;
  for(int n=1;n<=4;n++){
    uint32_t start=(n-1)*AttentionRing::period;
    ring.advance(start,n);
    ring.advance(start+1900,n);
    int peak=ring.brightness;
    assert(n<=3?peak>last:peak==last);
    assert(peak<=255 && ring.started==0);
    last=peak;
    RingPixels frame;
    ring.paint(frame);
    for(int y=0;y<240;y++)for(int x=0;x<240;x++){
      uint16_t c=frame.pixels[y][x];
      assert(c==frame.pixels[x][y] && c==frame.pixels[y][239-x]);
      float r2=(x-119.5f)*(x-119.5f)+(y-119.5f)*(y-119.5f);
      if(r2>=116*116 && r2<=117*117)assert(c && (c>>11)>(c&31));
    }
    ring.advance(start+3800,n);
    assert(ring.brightness>0 && ring.brightness<peak);
  }
  ring.advance(15200,0);ring.advance(15800,0);assert(!ring.brightness);
  uint32_t t=0xfffffe00u;
  ring.startPreview(t);
  for(int i=0;i<3;i++){
    ring.advance(t+i*3800,0);assert(ring.preview && ring.level==i+1);
  }
  ring.advance(t+11400,0);assert(!ring.preview && !ring.level);
  ring.startPreview(20000);ring.advance(20000,0);
  ring.advance(20600,3);assert(!ring.preview && ring.level==3);
  ring.advance(20700,1,false);assert(ring.brightness==143);
  ring.advance(21500,1,false);assert(ring.brightness==143);
}
static float luminance(uint16_t pixel) {
  auto linear=[](float x) { return x<=.04045f?x/12.92f:powf((x+.055f)/1.055f,2.4f); };
  return .2126f*linear((pixel>>11)/31.f)+.7152f*linear(((pixel>>5)&63)/63.f)+.0722f*linear((pixel&31)/31.f);
}
static void checkPalette(){
  float worst=100,eyeContrast=100;
  for(auto c:faceColors){
    uint16_t base=((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&31);
    float bg=luminance(base)+.05f;
    eyeContrast=fminf(eyeContrast,1.05f/bg);
    for(int index=1;index<eyes::Count;++index){
      auto phase=eyes::Phase(index);
      AttentionRing ring;
      int waiting=phase==eyes::Review?1:0;
      ring.advance(0,waiting,true,phase);
      float low=2, high=0;
      uint32_t time=0;
      for(uint32_t t=0;t<10500;t+=17){
        ring.advance(t,waiting,true,phase);
        assert(ring.color==ringColors[index] && ring.core>=0 && ring.core<=1);
        if(phase==eyes::Happy || phase==eyes::Rest){
          if(ring.core>high){high=ring.core;time=t;}
          if(t>3200)assert(!ring.brightness);
        }else if(t>=350 && ring.core<low){low=ring.core;time=t;}
      }
      ring.advance(time,waiting,true,phase);
      RingPixels fb;
      ring.paint(fb,base);
      for(int y=0;y<240;++y)for(int x=0;x<240;++x){
        float r2=(x-119.5f)*(x-119.5f)+(y-119.5f)*(y-119.5f);
        if(r2>=116*116 && r2<=117*117)
          worst=fminf(worst,(luminance(fb.pixels[y][x])+.05f)/bg);
      }
    }
  }
  printf("Worst RGB565 core contrast %.2f:1, eyes %.2f:1\n",worst,eyeContrast);
  assert(worst>=3 && eyeContrast>=12);
  AttentionRing r;
  r.advance(0,1,true,eyes::Happy);
  assert(r.phase==eyes::Review);
  r.advance(400,0,true,eyes::Concerned);
  assert(r.phase==eyes::Concerned);
}
static void checkReactions(){
  Stroke stroke;
  stroke.begin(70,120);
  assert(!stroke.move(160,124,320)); // Ordinary swipe
  assert(!stroke.move(154,125,370) && !stroke.move(159,126,410));
  assert(!stroke.move(74,130,680) && stroke.move(150,115,950));
  assert(!stroke.move(74,117,1200)); // One reaction per contact
  stroke.begin(90,65);
  assert(!stroke.move(130,130,100) && !stroke.tracking);
  stroke.begin(90,65);
  assert(!stroke.move(130,66,2700) && !stroke.tracking);

  Reactions body;
  eyes::Animator a;
  Axes flat={0,0,1},still={0,0,0};
  for(uint32_t t=0;t<=17000;t+=10)
    body.sample(t,flat,{.4f,-.6f,.7f},false);
  assert(body.sleepy(17000) && body.pose(17000,a).alpha==0);
  for(uint32_t t=17010;t<=17100;t+=10)
    body.sample(t,{.12f,0,1.15f},{0,41,0},false);
  assert(!body.sleepy(17100) && body.mood==Reactions::Wake);
  for(uint32_t t=17110;t<19110;t+=10){
    body.tick(t);body.sample(t,{.65f,0,.76f},still,false);
  }
  assert(body.lean<-10 && body.mood==Reactions::Normal);
  for(uint32_t t=19110;t<=19850;t+=10){
    body.tick(t);body.sample(t,flat,still,false);
  }
  assert(body.mood==Reactions::Land);
  body.alert(19850);
  for(int i=0;i<7;++i){
    body.sample(19950+100*i,{i%2?-.8f:.8f,0,1},still,false);
    if(i<2)assert(body.mood==Reactions::Normal);
    if(i==2)assert(body.mood==Reactions::Dizzy);
  }
  assert(body.mood==Reactions::Grumpy && body.pose(20800,a).anger==1);
  body.tick(22900);assert(body.mood==Reactions::Normal);
  body.react(Reactions::Love,23000);
  assert(body.pose(23400,a).heart==1);
  for(int i=0;i<8;++i)body.sample(23100+100*i,{i%2?-.8f:.8f,0,1},still,true);
  assert(body.mood==Reactions::Love);
  body.alert(23900);assert(body.pose(23900,a).heart==0);
  for(int state=0;state<eyes::Count;++state){
    a.current=eyes::poses[state];
    for(int mood=0;mood<=Reactions::Land;++mood){
      body.react(Reactions::Mood(mood),0);
      for(uint32_t t=0;t<2400;t+=33){
        EyePixels fb;
        body.tick(t);body.paint(fb,t,a,0);
        assert(fb.count>0);
      }
    }
  }
  body.alert(0xffffff00u);
  assert(!body.sleepy(400) && body.sleepy(17500));

  // The dial can live at an angle. Replay the cadence seen with SPI active.
  Reactions stand;
  const Axes dock={-.785f,.159f,-.495f};
  bool landed=false;
  for(uint32_t t=0;t<7400;t+=44){
    stand.tick(t);
    stand.sample(t,t<2000 || t>=5300?dock:Axes{0,-.82f,-.45f},{.6f,2.1f,0},false);
    if(t<2000)assert(fabsf(stand.lean)<.01f);
    if(t>2300 && t<2700)assert(stand.mood==Reactions::Wake);
    if(t>5300 && stand.mood==Reactions::Land)landed=true;
  }
  assert(landed);
}
int main(){
  checkReactions();
  checkPalette();
  checkRing();
  checkEyes();
  Dial d;
  d.tap(120,120);assert(d.page==Agents && !d.connected && d.n==0);
  assert(d.target(120,93)==Dial::None);
  d.back();assert(d.page==Face);
  Roster first;
  assert(first.add(7,Waiting,"Kitchen","Cart","Reply needed"));
  assert(!first.add(7,Waiting,"Kitchen","Duplicate","Ignored"));
  assert(first.add(8,Working,"Kitchen","Stock","Syncing"));
  assert(first.add(9,Thinking,"Desk","Plan","Reading"));
  assert(first.add(10,Working,"Garage","Test","Running"));
  assert(first.add(11,Done,"Past","Saved","Finished"));
  d.install(first);
  assert(d.page==Face && d.connected && d.data.active==4 && d.data.waiting==1);
  assert(d.target(120,215)==Dial::Main);
  d.tap(120,120);assert(d.page==Request && d.selected==7);
  checkControl(d,layout::primary,Dial::Main);
  checkControl(d,layout::more,Dial::More);
  assert(d.tap(120,158)==7 && d.send==Dial::HandOff);
  d.tap(120,201);assert(d.page==Receipt && d.result==Dial::Later && d.waiting==1);
  checkControl(d,layout::proceed,Dial::Main);
  d.tap(120,182);assert(d.page==Face);
  Roster both;
  both.add(12,Permission,"Desk","Run command?","make test");
  both.add(7,Waiting,"Kitchen","Cart","Reply needed");
  d.tap(120,120);d.install(both);
  assert(d.page==Request && d.selected==7 && d.queue[0]==7);
  checkControl(d,layout::count,Dial::Next);
  d.tap(171,47);assert(d.selected==12);
  assert(d.tap(120,158)==12 && d.send==Dial::Allow);
  d.tap(120,201);assert(d.page==Options);
  for(int k=0;k<3;++k)checkControl(d,layout::choices[k],Dial::Control(Dial::Row1+k));
  assert(d.tap(120,193)==12 && d.send==Dial::Deny);
  d.tap(120,143);assert(d.result==Dial::Later && d.nextKey()==7);
  d.tap(120,182);assert(d.selected==7);
  d.tap(120,201);assert(d.queue[0]==12);
  d.tap(120,182);assert(d.selected==12);
  d.install(first);assert(d.page==Receipt && d.result==Dial::Expired);
  d.tap(120,182);assert(d.page==Request && d.selected==7);
  d.back();d.step(1);assert(d.page==Agents && d.n==4);
  checkControl(d,layout::back,Dial::Back);
  checkControl(d,layout::project,Dial::Switch);
  for(int k=0;k<3;k++)checkControl(d,layout::rows[k],Dial::Control(Dial::Row1+k));
  for(int y:{69,118,168})assert(d.target(120,y)==Dial::None);
  assert(!d.step(-1) && d.step(1) && !d.step(1));
  d.tap(120,93);assert(d.selected==8 && d.page==Detail);
  checkControl(d,layout::open,Dial::Main);
  assert(!d.tap(120,131));
  Roster next;
  assert(next.add(9,Waiting,"Desk","Plan","Confirm"));
  assert(next.add(8,Thinking,"Kitchen","Stock","Reading"));
  d.install(next);assert(d.selected==8 && d.tap(120,186)==8);
  assert(d.step(-1) && d.selected==9 && d.page==Request);
  d.back();d.install(first);assert(!d.selected);
  d.tap(120,93);
  d.back();d.tap(142,47);assert(d.page==Filters);
  d.tap(120,143);assert(d.filter==Dial::Attention && d.n==1 && d.data.rows[d.ids[0]].key==7);
  d.tap(142,47);assert(d.step(1));
  d.tap(120,193);assert(d.filter==Dial::Project && d.n==2);
  d.tap(120,93);assert(d.selected==7);
  d.install(next);assert(d.page==Receipt && d.n==1);
  d.back();d.browse(Dial::Project);
  d.install(first);d.tap(142,47);d.tap(120,193);assert(d.filter==Dial::Recent && d.n==1);
  d.tap(120,93);assert(d.tap(120,186)==11);
  d.disconnect();assert(!d.connected && d.data.count==0 && d.page==Face && !d.selected);
  assert(!d.data.rows[0].key && !d.data.rows[0].title[0]);
  d.install(Roster{});d.step(1);checkControl(d,layout::action,Dial::Main);
  d.back();for(int i=1;i<=eyes::Count;i++){
    assert(d.step(-1) && d.page==Face && d.reaction==i%eyes::Count);
  }
}
