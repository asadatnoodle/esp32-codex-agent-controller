#pragma once
// Narrow browser adapter for display.h. Shape primitives go to canvas, glyphs
// and touch geometry come straight from the firmware.
#include <stdint.h>
using size_t=__SIZE_TYPE__;
extern "C" {
void box(int,int,int,int,int,int,int);
void dot(int,int,float,int,int);
void line(int,int,int,int,float,int);
void arc(int,int,int,int,int,int,int);
void pixel(int,int,int);
void *memcpy(void *dst,const void *src,size_t n){
  auto *a=(char *)dst;auto *b=(const char *)src;
  while(n--)*a++=*b++;
  return dst;
}
void *memset(void *dst,int v,size_t n){
  auto *a=(char *)dst;
  while(n--)*a++=v;
  return dst;
}
}
inline int max(int a,int b){return a>b?a:b;}
struct String {
  char value[128]={};
  String(const char *s=""){while(*s && length()<127) value[length()]=*s++;}
  explicit String(int n){
    int j=0;
    if(n>=10)value[j++]='0'+n/10;
    value[j]='0'+n%10;
  }
  int length() const {int n=0;while(value[n])++n;return n;}
  const char* begin() const {return value;}
  const char* end() const {return value+length();}
  void remove(int start){value[start]=0;}
  void remove(int,int n){*this=substring(n);}
  int lastIndexOf(char c,int i) const {while(i>=0 && value[i]!=c)--i;return i;}
  String substring(int start,int stop=127) const {
    String s(value+start);s.remove(stop-start);return s;
  }
  void trim(){while(*value==' ')*this=substring(1);}
  String& operator+=(const String &s){
    int i=length();for(char c:s)if(i<127)value[i++]=c;
    value[i]=0;return *this;
  }
};
inline String operator+(String a,const String &b){return a+=b;}
inline String operator+(String a,int n){return a+=String(n);}
struct TFT_eSPI {void init(){} void setRotation(int){} void fillScreen(int){}};
struct TFT_eSprite {
  TFT_eSprite(TFT_eSPI*){}
  void setColorDepth(int){}
  void *createSprite(int,int){return this;}
  void pushSprite(int,int){}
  void fillSprite(int c){box(0,0,240,240,0,c,1);}
  void drawPixel(int x,int y,int c){pixel(x,y,c);}
  void fillSmoothRoundRect(int x,int y,int w,int h,int r,int c,int){box(x,y,w,h,r,c,1);}
  void drawRoundRect(int x,int y,int w,int h,int r,int c){box(x,y,w,h,r,c,0);}
  void drawFastHLine(int x,int y,int w,int c){box(x,y,w,1,0,c,1);}
  void fillSmoothCircle(int x,int y,float r,int c,int){dot(x,y,r,c,1);}
  void drawSmoothCircle(int x,int y,float r,int c,int){dot(x,y,r,c,0);}
  void drawWideLine(int x,int y,int a,int b,float w,int c,int){line(x,y,a,b,w,c);}
  void drawSmoothArc(int x,int y,int r,int i,int a,int b,int c,int,bool){arc(x,y,r,i,a,b,c);}
  uint16_t alphaBlend(int a,uint16_t fg,uint16_t bg){
    int result=0;
    int masks[]={0xf800,0x07e0,0x001f};for(int mask:masks)
      result|=(((fg&mask)*a+(bg&mask)*(255-a))/255)&mask;
    return result;
  }
};
