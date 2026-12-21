// The offline preview uses fixtures only. The USB firmware contains no sample chats.
#include "../../src/display.h"
using namespace dial;
Display ui;
Roster preview;
extern "C" {
void init(){
  ui.d.disconnect();ui.feedback="";
  preview.clear();
  preview.add(1,Waiting,"Studio","Checkout tests","Reply needed in Codex");
  preview.add(2,Working,"Studio","Product sync","Checking the product catalog");
  preview.add(3,Thinking,"Timer","Watch timer","Reviewing the timer controls");
  preview.add(4,Done,"Notes","Draft outline","Organizing the project notes");
  preview.phase=eyes::Review;
  ui.d.install(preview);
}
void draw(){ui.draw();}
void tick(unsigned ms,int motion){ui.motion=motion;ui.tick(ms);}
int page(){return ui.d.page;}
int waiting(){return ui.d.data.waiting;}
int remaining(){return preview.count==4;}
int target(int x,int y){return ui.d.target(x,y);}
void press(int c){ui.pressed=Dial::Control(c);}
void input(int type,int x,int y){
  ui.pressed=Dial::None;
  ui.feedback="";
  if(type==0){
    if(ui.d.tap(x,y)>0)ui.feedback="Preview only";
  }else if(type==1)ui.d.step(y);
  else if(type==2)ui.d.back();
  else if(type==3 && remaining()){
    preview.add(5,Waiting,"Notes","Document review","File edit approval needed");
    Agent added=preview.rows[4];
    for(int i=4;i>0;--i)preview.rows[i]=preview.rows[i-1];
    preview.rows[0]=added;
    ui.d.install(preview);
  }else if(type==4)init();
  else if(type==5 && (ui.d.page==Face || ui.d.page==Agents))ui.d.browse(Dial::Recent);
}
}
