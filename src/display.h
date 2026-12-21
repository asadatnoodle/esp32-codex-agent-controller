#pragma once
#include <TFT_eSPI.h>
#include "dial.h"
#include "glyphs.h"

namespace dial {
using Color = uint16_t;
constexpr Color rgb(unsigned c) {
  return ((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&0x1f);
}
constexpr Color bg=rgb(0x080a0d), white=rgb(0xf7f9fc), muted=rgb(0xb7bfca),
    panel=rgb(0x22262e), gold=rgb(0xffca78), red=rgb(0xff8a7f),
    blue=rgb(0x82c2ff), green=rgb(0x75e6b4);
Color tone(const Task &t) {
  const Color colors[]={blue,gold,red,green,muted};
  return t.later?gold:colors[t.state];
}
String countText(int n) { return String(n)+(n==1?" needs you":" need you"); }
struct MacChat { String id, project, name; };
struct Display {
  TFT_eSPI lcd;
  TFT_eSprite fb{&lcd};
  Dial d;
  MacChat mac[maxChats];
  String feedback;
  bool connected=false;
  bool begin() {
    lcd.init(); lcd.setRotation(0); lcd.fillScreen(bg);
    fb.setColorDepth(16);
    return fb.createSprite(240,240)!=nullptr;
  }
  int width(const String &s,const Font &font) {
    int w=0;
    for(char c:s) if(c>=32 && c<=126) w+=font.glyphs[c-32].advance;
    return w;
  }
  String fit(String s,const Font &font,int maxW) {
    if(width(s,font)<=maxW)return s;
    while(s.length() && width(s+"...",font)>maxW)s.remove(s.length()-1);
    return s+"...";
  }
  void text(String s,int cx,int cy,const Font &font,Color ink=white,Color paper=bg,int maxW=217) {
    s=fit(s,font,maxW);
    int x=cx-width(s,font)/2;
    for(char c:s) {
      if(c<32 || c>126)continue;
      auto &g=font.glyphs[c-32];
      auto pixels=font.pixels+g.offset;
      for(int y=0,i=0;y<g.height;y++) for(int col=0;col<g.width;col++,i++) {
        int a=(i&1)?pixels[i/2]&15:pixels[i/2]>>4;
        if(a) fb.drawPixel(x+g.x+col,cy+font.center+g.y+y,a==15?ink:fb.alphaBlend(a*17,ink,paper));
      }
      x+=g.advance;
    }
  }
  void wrap(String s,int cy,const Font &font,int maxW,int lines=2) {
    String rows[3];int n=0;
    while(n<lines && s.length()) {
      int p=s.length();
      if(n!=lines-1) {
        while(p>1 && width(s.substring(0,p),font)>maxW)p--;
        if(p<int(s.length())) {
          int space=s.lastIndexOf(' ',p);
          if(space>0)p=space;
        }
      }
      rows[n++]=s.substring(0,p);
      s.remove(0,p);s.trim();
    }
    for(int i=0;i<n;i++)text(rows[i],120,cy+20*i-(n-1)*10,font,white,bg,maxW);
  }
  void rect(int x,int y,int w,int h,Color fill,int r=18){
    fb.fillSmoothRoundRect(x,y,w,h,r,fill,bg);
  }
  void button(String s,int x,int y,int w,Color fill,Color ink=white,int h=41) {
    rect(x-w/2,y-h/2,w,h,fill,h/2-1);
    text(s,x,y,smallFont,ink,fill,w-9);
  }
  void pair(String a,String b,Color accent) {
    button(a,71,163,84,panel);button(b,169,163,98,accent,bg);
  }
  void heading(String s,bool down=false){
    int w=width(fit(s,bodyFont,116),bodyFont);
    int x=down?120+w/2+6:120-w/2-8;
    if(down){
      fb.drawWideLine(x-4,28,x,32,1.8,muted,bg);fb.drawWideLine(x,32,x+4,28,1.8,muted,bg);
    }else{
      fb.drawWideLine(x+2,25,x-3,30,1.8,muted,bg);fb.drawWideLine(x-3,30,x+2,35,1.8,muted,bg);
    }
    text(s,down?113:126,30,bodyFont,white,bg,116);
  }
  void footer(){
    int n=d.waiting();
    text(n?countText(n):"Home",120,207,smallFont,n?gold:muted);
  }
  void card(String title,String subtitle,Color color,bool reverse=false){
    rect(19,89,202,61,panel);
    text(title,120,reverse?130:108,width(title,boldFont)>187?bodyFont:boldFont,white,panel,185);
    text(subtitle,120,reverse?105:132,smallFont,color,panel,181);
  }
  void home(){
    text(connected?"Mac chats  >":"Mac offline  >",120,29,smallFont,connected?blue:muted);
    int first=d.next();
    text(first<0?"All clear":countText(d.waiting()),120,62,largeFont);
    if(first>=0) {
      Task &t=d.tasks[first];
      String status=t.later?"Later":t.state==Blocked?"Blocked":"Needs input";
      card(t.name,String(projects[t.project])+" / "+status,tone(t),true);
    } else card("Browse agents","No requests",green,true);
    button(first>=0?"Inbox":"Replay",78,175,74,panel);
    button("Agents",162,175,81,white,bg);
    text("DEMO",120,213,smallFont,muted);
  }
  void rail(int i,int n,Color color) {
    for(int j=0;j<n;j++) {
      float a=(j-(n-1)/2.f)*min(0.159f,1.25f/n);
      int x=120+112*cosf(a),y=120+112*sinf(a);
      if(i==j) fb.drawWideLine(x,y-3,x,y+3,3.5,color,bg);
      else fb.fillCircle(x,y,2,rgb(0x646d7a));
    }
  }
  void picker(){
    bool queue=d.page==Inbox, projectsPage=d.page==Projects, chats=d.page==Chats;
    heading(chats?"Mac chats":projectsPage?"Projects":queue?"Inbox":projects[d.project],d.page==Agents);
    if(chats && !d.chats) {
      text(connected?"No chats":"Mac offline",120,99,boldFont);
      text(connected?"Waiting for chats":"Run make bridge",120,128,bodyFont,muted);
      text("Home",120,207,smallFont);return;
    }
    int ids[taskCount],i=0,n;
    if(chats) {n=d.chats;i=d.chat;}
    else if(projectsPage){n=3;i=d.project;}
    else {n=d.list(ids,queue);while(i<n && ids[i]!=d.selected)i++;}
    if(!n || i>=n){d.page=Home;home();return;}
    for(int k=-1;k<=1;k++){
      if(k && (n==1 || (n==2 && (i+k<0 || i+k>1))))continue;
      int j=(i+k+n)%n;
      String title,sub;
      Color color=blue;
      if(chats) {
        title=mac[j].name;sub=mac[j].project;
      } else if(projectsPage) {
        title=projects[j];int count=0,needs=0;
        for(auto &a:d.tasks) if(a.project==j){count++;if(a.needs())needs++;}
        sub=String(count)+" agents";
        if(needs){sub+=" / "+countText(needs);color=gold;}
      } else {
        Task &t=d.tasks[ids[j]];
        title=t.name;color=tone(t);
        sub=queue?String(projects[t.project])+(t.later?" / Later":t.state==Blocked?" / Blocked":" / Input"):String(t.later?"Deferred":t.status);
      }
      if(!k) {card(title,sub,color);rail(i,n,color);}
      else {
        int y=120+k*53;
        title=fit(title,smallFont,160);
        fb.fillSmoothCircle(113-width(title,smallFont)/2,y,3,color,bg);
        text(title,126,y,smallFont,muted);
      }
    }
    if(chats) text(String(i+1)+" of "+n,120,208,smallFont,blue);
    else if(queue||projectsPage)text(queue?"All agents":"Home",120,208,smallFont,muted);
    else footer();
  }
  void request(){
    Task &a=d.task();
    heading(projects[d.project]);
    text(a.name,120,73,boldFont);
    wrap(a.needs()?a.question:a.status,110,bodyFont,208);
    if(a.needs())pair("More",a.action,tone(a));
    else button(a.state==Done?"Mark read":"Back",120,163,126,white,bg);
    footer();
  }
  void more(){
    heading(projects[d.project]);
    text(d.task().name,120,56,bodyFont);
    button("Later",120,89,165,panel,white,37);
    button("Open on Mac",120,131,165,panel,white,37);
    button(d.selected==5?"Pause on lock":d.task().state==Blocked?"Skip retry":"Deny",120,173,141,panel,red,37);
    text("DEMO",120,211,smallFont,muted);
  }
  void receipt(){
    Task &t=d.task();Color c=t.later?gold:t.state==Idle?muted:green;
    text(d.receipt,120,45,bodyFont,c,bg,174);
    text(t.name,120,88,boldFont);
    text(projects[t.project],120,116,bodyFont,muted);
    int next=d.next();
    if(next>=0)pair("Agents",d.tasks[next].later?"Deferred":"Next",white);
    else button("All agents",120,163,134,white,bg);
    footer();
  }
  void chat(){
    heading("Mac chats");
    text(mac[d.chat].project,120,62,smallFont,blue,bg,178);
    wrap(mac[d.chat].name,103,bodyFont,205,3);
    button(feedback.length()?feedback:"Open on Mac",120,164,148,blue,bg);
    text("Home",120,210,smallFont,muted);
  }
  void draw(){
    fb.fillSprite(bg);
    switch(d.page){
      case Home:home();break;
      case Request:request();break;
      case More:more();break;
      case Receipt:receipt();break;
      case Chat:chat();break;
      default:picker();
    }
    fb.pushSprite(0,0);
  }
};
}
