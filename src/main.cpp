#include <Arduino.h>
#include <Wire.h>
#include <esp_ota_ops.h>
#include "display.h"

using namespace dial;
namespace {
constexpr int backlight=2, touchReset=13, irq=5, touchAddr=0x15;
Display ui;
Dial &d=ui.d;
volatile bool interrupted=false;
bool pressing=false, ready=false, cancelled=false, held=false;
uint32_t pressAt=0;
int startX,startY,lastX,lastY,chip=-1;
uint32_t lastSample=0, lastContact=0, lastRelease=0, heartbeat=0, feedbackAt=0;
String line;
Roster pending;
int expected=-1;
bool overflow=false;
Dial::Decision pendingAction=Dial::NoDecision;
int pendingKey=0;

void IRAM_ATTR touched(){interrupted=true;}
bool readTouch(uint8_t reg,uint8_t *buf,size_t n){
  Wire.beginTransmission(touchAddr); Wire.write(reg);
  if(Wire.endTransmission(false)!=0 || Wire.requestFrom(uint8_t(touchAddr),n,true)!=n)return false;
  for(size_t i=0;i<n;++i)buf[i]=Wire.read();
  return true;
}
void status(){
  Serial.printf("DIAL 1 screen=%s selected=%d touch=%02x slot=%s roster=2 attention=1 live=%d phase=%d active=%d waiting=%d rows=%d total=%d ring=%d light=%d preview=%d uptime=%lu colors=1 base=%u rim=%06lx\n",
    screens[d.page],d.selected,chip,esp_ota_get_running_partition()->label,d.connected,int(ui.animator.phase),
    d.data.active,d.data.waiting,d.length(),d.data.count,ui.ring.level,ui.ring.brightness,int(ui.ring.preview),millis(),ui.baseIndex,(unsigned long)ui.ring.color);
}
void refresh(){ui.draw();status();}
void gesture(int x,int y,int dx,int dy,bool physical){
  ui.feedback="";
  ui.pressed=Dial::None;
  if(ui.ring.preview){
    ui.ring.preview=false;
    if(dx*dx+dy*dy<18*18){refresh();return;}
  }
  if(abs(dy)>=26 && abs(dy)>abs(dx))d.step(dy<0?1:-1);
  else if(dx>=32)d.back();
  else if(dx<=-32 && (d.page==Agents || d.page==Face))d.browse(Dial::Recent);
  else if((!physical || !cancelled) && dx*dx+dy*dy<18*18 && d.target(x,y)==d.target(x+dx,y+dy)){
    int index=d.tap(x,y);
    if(index>0 && physical && d.connected && !pendingKey){
      pendingKey=index;pendingAction=d.send;feedbackAt=millis();
      if(d.send==Dial::HandOff)Serial.printf("OPEN %d\n",index);
      else Serial.printf("DECIDE %d %s\n",index,d.send==Dial::Allow?"allow":"deny");
      if(d.page==Detail)ui.feedback="Opening...";
      else d.receipt(Dial::Sending);
    }
  }
  refresh();
}
void release(){
  pressing=false;
  lastRelease=millis();
  Serial.printf("TOUCH %d %d %d %d\n",startX,startY,lastX-startX,lastY-startY);
  if(held){refresh();return;}
  gesture(startX,startY,lastX-startX,lastY-startY,true);
}
void pollTouch(){
  uint32_t now=millis();
  if(!interrupted && (!pressing || now-lastSample<12))return;
  interrupted=false;lastSample=now;
  uint8_t r[6];
  if(!readTouch(1,r,6)) {
    if(pressing && now-lastContact>160){
      pressing=false;ui.pressed=Dial::None;ui.draw();
    }
    return;
  }
  int x=((r[2]&15)<<8)|r[3], y=((r[4]&15)<<8)|r[5];
  bool up=(r[2]>>6)==1 || (r[1]&15)==0;
  // A poll may consume the lift before the matching IRQ is processed.
  // Permit an isolated up event for very fast taps, but never replay a lift.
  if(!pressing && now-lastRelease<140)return;
  if(x<240 && y<240 && (!up || x || y)){
    lastX=x;lastY=y;
    if(!pressing){
      startX=x;startY=y;pressing=true;cancelled=false;held=false;pressAt=now;
      ui.pressed=d.target(x,y);
      if(!up && ui.pressed!=Dial::None)ui.draw();
    } else if(!cancelled && (d.target(x,y)!=ui.pressed ||
              (x-startX)*(x-startX)+(y-startY)*(y-startY)>=18*18)){
      cancelled=true;
      if(!up && ui.pressed!=Dial::None){ui.pressed=Dial::None;ui.draw();}
    }
  }
  if(pressing && !held && !cancelled && d.page==Face && !d.waiting &&
     ui.pressed==Dial::Main && now-pressAt>=1000){
    held=true;ui.pressed=Dial::None;
    ui.previewRing();refresh();
  }
  if(pressing && up)release();
  lastContact=now;
}
void offline(){
  expected=-1;pending.clear();d.disconnect();ui.feedback="";pendingKey=0;ui.ring=AttentionRing{};
  if(pressing)cancelled=true;
  ui.draw();
}
void serialCommand(const String &s){
  int x,y,dx,dy;
  if(s=="STATUS")status();
  else if(s.startsWith("BASE ")){
    if(s.length()!=6 || s[5]<'0' || unsigned(s[5]-'0')>=faceCount){Serial.println("ERROR");return;}
    ui.baseIndex=s[5]-'0';
    if(d.page==Face)ui.draw();
    Serial.printf("BASE OK %u\n",ui.baseIndex);
  }
  else if(s=="OFFLINE")offline();
  else if(s=="RESET"){d.browse();d.back();ui.ring=AttentionRing{};refresh();}
  else if(s=="RING PREVIEW"){ui.previewRing();refresh();}
  else if(s=="FRAME"){
    Serial.println("RGB565 240 240");
    Serial.write((const uint8_t*)ui.fb.getPointer(),240*240*2);
    Serial.println();
  }else if(sscanf(s.c_str(),"GESTURE %d %d %d %d",&x,&y,&dx,&dy)==4){
    gesture(x,y,dx,dy,false);
  }else if(s.startsWith("BEGIN ")){
    pending.clear();expected=-1;
    if(sscanf(s.c_str(),"BEGIN %d %d",&x,&y)==2 && x>=0 && x<eyes::Count && y>=0 && y<=capacity){
      pending.phase=eyes::Phase(x);expected=y;
      Serial.println("READY");
    }else Serial.println("ERROR");
  }else if(s.startsWith("ROW ")){
    int a=s.indexOf('\t'),b=s.indexOf('\t',a+1),c=s.indexOf('\t',b+1);
    if(a>4 && b>a && c>b && pending.count<expected &&
       sscanf(s.c_str(),"ROW %d %d",&x,&y)==2 &&
       pending.add(x,y,s.substring(a+1,b).c_str(),s.substring(b+1,c).c_str(),s.substring(c+1).c_str())){
      Serial.printf("ROW OK %d\n",x);
    }else{expected=-1;Serial.println("ERROR");}
  }else if(s=="COMMIT"){
    if(expected<0 || pending.count!=expected){Serial.println("ERROR");return;}
    // Don't allow a new ordering to redirect an in-flight touch.
    if(pressing && (d.page!=Face || d.waiting || pending.waiting)){
      cancelled=true;ui.pressed=Dial::None;
    }
    int previous=d.selected;
    d.install(pending);expected=-1;pending.clear();heartbeat=millis();
    if(previous!=d.selected)ui.feedback="";
    ui.draw();
    Serial.printf("SYNC %d %d %d %d\n",d.data.phase,d.data.active,d.data.waiting,d.data.count);
  }else if(s=="BEAT"){
    if(d.connected){heartbeat=millis();Serial.println("ALIVE");}
    else Serial.println("RESYNC");
  }else if(pendingKey && ((pendingAction==Dial::HandOff && (s=="OPENED" || s=="FAILED")) ||
           (pendingAction!=Dial::HandOff && (s==String("SENT ")+pendingKey || s==String("MISSED ")+pendingKey)))){
    bool ok=s=="OPENED" || s.startsWith("SENT ");
    if(d.selected==pendingKey){
      if(d.page==Receipt && d.result==Dial::Sending)d.receipt(ok?pendingAction:Dial::Expired);
      else if(d.page==Detail){ui.feedback=ok?"Sent to Mac":"Try again";feedbackAt=millis();}
      ui.draw();
    }
    pendingKey=0;
  }
}
}

void setup(){
  Serial.begin(115200);
  pinMode(0,INPUT_PULLUP);
  pinMode(backlight,OUTPUT);digitalWrite(backlight,LOW);
  Wire.begin(6,7,400000);Wire.setTimeOut(20);
  pinMode(irq,INPUT_PULLUP);pinMode(touchReset,OUTPUT);
  digitalWrite(touchReset,HIGH);delay(50);digitalWrite(touchReset,LOW);delay(8);
  digitalWrite(touchReset,HIGH);delay(100);
  uint8_t id;
  if(readTouch(0xa7,&id,1))chip=id;
  attachInterrupt(digitalPinToInterrupt(irq),touched,FALLING);
  ready=ui.begin();
  if(ready)refresh();else Serial.println("DIAL ERROR framebuffer");
  digitalWrite(backlight,HIGH);
}
void loop(){
  if(!ready){delay(100);return;}
  pollTouch();
  while(Serial.available()){
    char c=Serial.read();
    if(c=='\n'){if(!overflow)serialCommand(line);else Serial.println("ERROR");line="";overflow=false;}
    else if(c!='\r'){if(line.length()<238)line+=c;else overflow=true;}
  }
  if(d.connected && millis()-heartbeat>8000)offline();
  if(pendingKey && millis()-feedbackAt>6000){
    pendingKey=0;
    if(d.page==Receipt && d.result==Dial::Sending){d.receipt(Dial::Expired);ui.draw();}
  }
  if(ui.feedback.length() && millis()-feedbackAt>2200){
    ui.feedback="";if(d.page==Detail)ui.draw();
  }
  ui.tick(millis());
  delay(2);
}
