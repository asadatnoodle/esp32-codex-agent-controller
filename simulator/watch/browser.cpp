// Only the offline simulator has sample chats and local decision acknowledgments.
#include "../../src/display.h"
using namespace dial;
Display ui;
Roster preview;
extern "C" {
void syncPreview(){
  preview.active=preview.waiting=0;
  for(int i=0;i<preview.count;i++){
    preview.active+=preview.rows[i].active();
    preview.waiting+=preview.rows[i].needs();
  }
  preview.phase=preview.waiting?eyes::Review:eyes::Focused;
  ui.d.install(preview);
}
void init(){
  ui.d.disconnect();ui.feedback="";ui.ring=AttentionRing{};
  preview.clear();
  preview.add(1,Permission,"Duo","Checkout","Run the checkout tests locally?");
  preview.add(2,Working,"SAEE","Storefront","Building a private store preview");
  preview.add(3,Working,"Duo","Product sync","Testing product sync");
  preview.add(4,Thinking,"ESP32","Touch controls","Checking swipe gestures");
  preview.add(5,Done,"Rounds","Timer tests","Timer tests passed");
  syncPreview();
}
void draw(){ui.draw();}
void tick(unsigned ms,int motion){ui.motion=motion;ui.tick(ms);}
int page(){return ui.d.page;}
int waiting(){return ui.d.waiting;}
int remaining(){
  for(int i=0;i<4;i++)if(!preview.rows[i].needs())return i+1;
  return 0;
}
int target(int x,int y){return ui.d.target(x,y);}
void press(int c){ui.pressed=Dial::Control(c);}
void input(int type,int x,int y){
  ui.pressed=Dial::None;
  ui.feedback="";
  Dial &d=ui.d;
  if(type==8){ui.previewRing();return;}
  if(ui.ring.preview && type==0){ui.ring.preview=false;return;}
  if(type==0){
    int key=d.tap(x,y);
    if(key && d.send==Dial::HandOff){
      if(d.page==Detail)ui.feedback="Preview only";
      else d.receipt(Dial::HandOff);
    }else if(key){
      auto &a=preview.rows[preview.find(key)];
      a.status=d.send==Dial::Allow?Working:Stopped;
      copyLabel(a.activity,d.send==Dial::Allow?"Running the task":"Request denied");
      d.receipt(d.send);syncPreview();
    }
  }else if(type==1)d.step(y);
  else if(type==2)d.back();
  else if(type==3 && remaining()){
    const char *questions[]={"Run the checkout tests locally?","Build a private store preview?",
                             "Retry the failed sync test?","Run the touch simulator?"};
    int i=remaining()-1;
    preview.rows[i].status=Permission;
    copyLabel(preview.rows[i].activity,questions[i]);syncPreview();
  }else if(type==4)init();
  else if(type==5 && (d.page==Face || d.page==Agents))d.browse(Dial::Recent);
  else if(type==6){
    init();preview.rows[0].status=Working;preview.rows[4].status=Working;syncPreview();
  }else if(type==7){preview.rows[4].status=Done;syncPreview();}
}
}
