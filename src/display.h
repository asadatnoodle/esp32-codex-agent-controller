#pragma once
#include <TFT_eSPI.h>
#include "dial.h"
#include "glyphs.h"

namespace dial {
using Color = uint16_t;
constexpr Color rgb(unsigned c) {
  return ((c>>8)&0xf800)|((c>>5)&0x7e0)|((c>>3)&0x1f);
}
constexpr Color bg=rgb(0x000000), white=rgb(0xf7f9fc), muted=rgb(0xb7bfca),
    panel=rgb(0x222225), gold=rgb(0xffca78), red=rgb(0xff8a7f),
    blue=rgb(0x73c7ff), green=rgb(0x75e6b4);
struct Display {
  TFT_eSPI lcd;
  TFT_eSprite fb{&lcd};
  Dial d;
  String feedback;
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
  void wrap(String s,int cy,const Font &font,int maxW,int lines=2,int spacing=20) {
    String rows[5];int n=0;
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
    for(int i=0;i<n;i++)text(rows[i],120,cy+spacing*i-(n-1)*spacing/2,font,white,bg,maxW);
  }
  Dial::Control pressed=Dial::None;
  // The screen is circular. Keep the entire active part of each control inside its chord.
  Color surface(Color normal,Dial::Control c){
    return pressed==c ? fb.alphaBlend(65,white,normal) : normal;
  }
  void pill(const layout::Frame &f,Color fill){
    fb.fillSmoothRoundRect(f.x-f.w/2,f.y-f.h/2,f.w,f.h,f.h/2-1,fill,bg);
  }
  void button(String s,const layout::Frame &f,Color color,Color ink,Dial::Control control) {
    Color fill=surface(color,control);
    pill(f,fill);
    const Font &font=width(s,bodyFont)<=f.w-14?bodyFont:smallFont;
    text(s,f.x,f.y,font,ink,fill,f.w-10);
  }
  void chevron(int x,int y,int dir,Color ink,Color fill,int length=5) {
    fb.drawWideLine(x-dir*length/2,y-length,x+dir*length/2,y,2.2,ink,fill);
    fb.drawWideLine(x+dir*length/2,y,x-dir*length/2,y+length,2.2,ink,fill);
  }
  void backButton(){
    const auto &f=layout::back;
    Color fill=surface(panel,Dial::Back);
    fb.fillSmoothCircle(f.x,f.y,f.w/2,fill,bg);
    chevron(f.x-1,f.y,-1,white,fill,7);
  }
  void heading(String title,bool change=false){
    backButton();
    const auto &f=layout::project;
    if(change) {
      Color fill=surface(rgb(0x152b40),Dial::Switch);
      pill(f,fill);
      text(title,f.x-8,f.y,width(title,bodyFont)<=65?bodyFont:smallFont,blue,fill,67);
      fb.drawWideLine(f.x+25,f.y-2,f.x+29,f.y+2,2,blue,fill);
      fb.drawWideLine(f.x+29,f.y+2,f.x+33,f.y-2,2,blue,fill);
    } else text(title,f.x,f.y,boldFont,white,bg,100);
  }
  void rail(int pos,int count,int visible=1){
    if(count<=visible)return;
    int extent=visible==1?42:53;
    int span=max(8,extent*visible/count);
    int start=270-extent/2;
    int a=start+pos*(extent-span)/(count-visible);
    fb.drawSmoothArc(120,120,116,114,start,start+extent,rgb(0x39393e),bg,true);
    fb.drawSmoothArc(120,120,116,114,a,a+span,white,bg,true);
  }
  Color accent(int status){
    const Color colors[]={muted,blue,blue,gold,red,green,muted,red};
    return colors[status];
  }
  void picker(){
    if(!d.connected){
      heading("Codex");text("Mac offline",120,103,boldFont);
      wrap("Connect USB and start the Mac bridge.",150,bodyFont,174,3);return;
    }
    bool filters=d.page==Filters;
    if(filters)heading("Show");
    else {
      String title=String(d.data.active)+" active";
      if(d.filter==Dial::Attention)title="Waiting";
      if(d.filter==Dial::Recent)title="Recent";
      if(d.filter==Dial::Project)title=d.project;
      heading(title,true);
      if(!d.n){
        text(d.filter==Dial::Recent?"No recent chats":d.filter==Dial::Attention?"All clear":"No active agents",120,100,boldFont);
        button(d.filter==Dial::All?"Recent chats":"All agents",layout::action,panel,white,Dial::Main);
        return;
      }
    }
    for(int k=0;k<3 && d.position()+k<d.length();k++){
      int i=d.position()+k;
      const auto &r=layout::rows[k];
      Color ink=blue,base=panel;
      String name,sub;
      if(filters){
        if(i==0){name="All agents";sub=String(d.data.active)+" active";}
        if(i==1){name="Needs you";sub=String(d.data.waiting)+" waiting";ink=gold;}
        if(i==2){name="Recent";sub="Past chats";ink=muted;}
        if(i>=3){
          const char *project=d.data.rows[d.projects[i-3]].project;
          name=project;int count=0,needs=0;
          for(int j=0;j<d.data.count;j++){
            const auto &a=d.data.rows[j];
            if(a.active() && same(a.project,project)){count++;needs+=a.status==Waiting;}
          }
          sub=String(count)+" active";
          if(needs){sub+=" / "+String(needs)+" waiting";ink=gold;}
        }
      }else{
        auto &a=d.data.rows[d.ids[i]];
        ink=accent(a.status);name=a.title;
        String state=labels[a.status];
        int available=r.w-26-width(state,smallFont)-width(" / ",smallFont);
        sub=available>=38?fit(a.project,smallFont,available)+" / "+state:state;
        if(a.status==Waiting || a.status==Blocked)base=fb.alphaBlend(34,ink,panel);
      }
      Color fill=surface(base,Dial::Control(Dial::Row1+k));
      pill(r,fill);
      text(name,120,r.y-9,bodyFont,white,fill,r.w-24);
      text(sub,120,r.y+10,smallFont,ink,fill,r.w-24);
    }
    rail(d.position(),d.length(),3);
    if(!filters && d.n==1){
      auto &a=d.data.rows[d.ids[0]];
      wrap(a.activity,161,smallFont,158,4,17);
    }
  }
  void detail(){
    int idx=d.data.find(d.selected);
    if(idx<0){d.back();picker();return;}
    auto &a=d.data.rows[idx];
    backButton();
    text(labels[a.status],140,47,bodyFont,accent(a.status),bg,98);
    text(a.project,120,76,smallFont,blue,bg,170);
    text(a.title,120,96,bodyFont,white,bg,199);
    wrap(a.activity,132,smallFont,192,3,17);
    button(feedback.length()?feedback:"Open on Mac",layout::open,blue,bg,Dial::Main);
    int pos=d.index();
    if(pos>=0)rail(pos,d.n);
  }
  eyes::Animator animator;
  uint32_t now=0,lastFrame=0,reactionAt=0;
  bool showingFace=false,motion=true;
  eyes::Phase shown=eyes::Welcome;
  void updateEyes(){
    if(!showingFace || d.reaction!=shown){
      reactionAt=now;shown=d.reaction;
    }
    if(now-reactionAt>=2400)shown=d.reaction=eyes::Welcome;
    uint32_t elapsed=showingFace?now-lastFrame:0;
    // The live phase survives the 2.4 s demo preview and normal redraws.
    eyes::Phase phase=d.connected && shown==eyes::Welcome ? d.data.phase : shown;
    animator.advance(pressed==Dial::Main?eyes::Curious:phase,now,elapsed>100?100:elapsed,motion);
    showingFace=true;lastFrame=now;
  }
  void tick(uint32_t ms){
    now=ms;
    if(d.page==Face && now-lastFrame>=34)draw();
  }
  void draw(){
    fb.fillSprite(bg);
    if(d.page!=Face)showingFace=false;
    switch(d.page){
      case Face:updateEyes();eyes::paint(fb,animator.current,animator.lid);break;
      case Detail:detail();break;
      default:picker();
    }
    fb.pushSprite(0,0);
  }
};
}
