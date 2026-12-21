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
bool pressing=false, ready=false;
int startX,startY,lastX,lastY,chip=-1;
uint32_t lastSample=0, lastContact=0, lastRelease=0, heartbeat=0, feedbackAt=0;
String line;

void IRAM_ATTR touched(){interrupted=true;}
bool readTouch(uint8_t reg,uint8_t *buf,size_t n){
  Wire.beginTransmission(touchAddr); Wire.write(reg);
  if(Wire.endTransmission(false)!=0 || Wire.requestFrom(uint8_t(touchAddr),n,true)!=n)return false;
  for(size_t i=0;i<n;++i)buf[i]=Wire.read();
  return true;
}
void status(){
  Serial.printf("DIAL 1 screen=%s selected=%d pending=%d deferred=%d touch=%02x psram=%u slot=%s mac=%d chats=%d uptime=%lu\n",
    screens[d.page],d.selected,d.waiting(),d.task().later,chip,ESP.getPsramSize(),
    esp_ota_get_running_partition()->label,ui.connected,d.chats,millis());
}
void refresh(){ui.draw();status();}
void gesture(int x,int y,int dx,int dy,bool physical){
  ui.feedback="";
  if(abs(dy)>=26 && abs(dy)>abs(dx))d.step(dy<0?1:-1);
  else if(dx>=32)d.back();
  else if(dx<=-32 && d.page==Home)d.page=Chats;
  else if(abs(dx)<18 && abs(dy)<18){
    int index=d.tap(x,y);
    if(index>=0 && physical && ui.connected && !ui.mac[index].id.isEmpty()){
      Serial.println("OPEN "+ui.mac[index].id);
      ui.feedback="Opening...";feedbackAt=millis();
    }
  }
  refresh();
}
void release(){
  pressing=false;
  lastRelease=millis();
  Serial.printf("TOUCH %d %d %d %d\n",startX,startY,lastX-startX,lastY-startY);
  gesture(startX,startY,lastX-startX,lastY-startY,true);
}
void pollTouch(){
  uint32_t now=millis();
  if(!interrupted && (!pressing || now-lastSample<12))return;
  interrupted=false;lastSample=now;
  uint8_t r[6];
  if(!readTouch(1,r,6)) {
    if(pressing && now-lastContact>160)pressing=false;
    return;
  }
  int x=((r[2]&15)<<8)|r[3], y=((r[4]&15)<<8)|r[5];
  bool up=(r[2]>>6)==1 || (r[1]&15)==0;
  // A poll may consume the lift before the matching IRQ is processed.
  // Permit an isolated up event for very fast taps, but never replay a lift.
  if(!pressing && now-lastRelease<140)return;
  if(x<240 && y<240 && (!up || x || y)){
    lastX=x;lastY=y;
    if(!pressing){startX=x;startY=y;pressing=true;}
  }
  if(pressing && up)release();
  lastContact=now;
}
void serialCommand(const String &s){
  int x,y,dx,dy;
  if(s=="STATUS")status();
  else if(s=="RESET"){d.resetDemo();refresh();}
  else if(s=="NEW"){d.arrive();refresh();}
  else if(s=="FRAME"){
    Serial.println("RGB565 240 240");
    Serial.write((const uint8_t*)ui.fb.getPointer(),240*240*2);
    Serial.println();
  } else if(sscanf(s.c_str(),"GESTURE %d %d %d %d",&x,&y,&dx,&dy)==4){
    gesture(x,y,dx,dy,false);
  } else if(s=="HELLO"){
    d.chats=0;d.chat=0;
    if(d.page==Chat)d.page=Chats;
    heartbeat=millis();ui.connected=true;
    Serial.println("DIAL READY");
  } else if(s.startsWith("ITEM ") && d.chats<maxChats){
    int a=s.indexOf('\t',5),b=s.indexOf('\t',a+1);
    if(a>5 && b>a && b<int(s.length())-1)
      ui.mac[d.chats++]={s.substring(5,a),s.substring(a+1,b),s.substring(b+1)};
  } else if(s=="END"){heartbeat=millis();refresh();}
  else if(s=="PING"){heartbeat=millis();Serial.println(ui.connected?"PONG":"HELLO?");}
  else if(s=="OPENED" || s=="FAILED"){
    ui.feedback=s=="OPENED"?"Sent to Mac":"Try again";feedbackAt=millis();
    if(d.page==Chat)refresh();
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
    if(c=='\n'){serialCommand(line);line="";}
    else if(c!='\r' && line.length()<190)line+=c;
  }
  static bool down=false;
  static uint32_t since=0;
  if(!digitalRead(0)){
    if(!down){down=true;since=millis();}
  }else if(down){
    down=false;
    if(millis()-since>1000)d.resetDemo();
    else if(millis()-since>30)d.arrive();
    refresh();
  }
  if(ui.connected && millis()-heartbeat>12000){
    ui.connected=false;
    for(auto &entry:ui.mac)entry=MacChat{};
    d.chats=0;d.chat=0;if(d.page==Chat)d.page=Chats;
    refresh();
  }
  if(ui.feedback.length() && millis()-feedbackAt>2200){
    ui.feedback="";if(d.page==Chat)refresh();
  }
  delay(2);
}
