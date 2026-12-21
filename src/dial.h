#pragma once
#include <stdint.h>
#include "layout.h"
#include "eyes.h"

namespace dial {
enum Screen { Face, Agents, Filters, Detail };
const char *const screens[]={"home","agents","filters","detail"};
constexpr int capacity=96;
enum Status { Quiet, Thinking, Working, Waiting, Blocked, Done, Stopped, Failed };
const char *const labels[]={"Inactive","Thinking","Working","Needs you","Error","Finished","Stopped","Failed"};
struct Agent {
  int key=0, status=0;
  char project[29]={}, title[61]={}, activity[109]={};
  bool active() const {return status>=Thinking && status<=Blocked;}
};
inline bool same(const char *a,const char *b){
  while(*a && *a==*b){++a;++b;}
  return *a==*b;
}
template<int N> inline void copyLabel(char (&out)[N],const char *s){
  int i=0;
  while(i<N-1 && s[i]){out[i]=s[i];++i;}
  out[i]=0;
}
struct Roster {
  Agent rows[capacity];
  int count=0,active=0,waiting=0;
  eyes::Phase phase=eyes::Welcome;
  int find(int key) const {
    for(int i=0;i<count;++i)if(rows[i].key==key)return i;
    return -1;
  }
  bool add(int key,int status,const char *project,const char *title,const char *activity){
    if(key<=0 || status<0 || status>Failed || count>=capacity || find(key)>=0 ||
       !*project || !*title || !*activity)return false;
    Agent &a=rows[count++];
    a.key=key;a.status=status;
    copyLabel(a.project,project);copyLabel(a.title,title);copyLabel(a.activity,activity);
    active+=a.active();waiting+=status==Waiting;
    return true;
  }
  void clear(){
    for(int i=0;i<count;i++)rows[i]=Agent{};
    count=active=waiting=0;phase=eyes::Welcome;
  }
};
struct Dial {
  enum Control { None, Back, Switch, Main, Row1, Row2, Row3 };
  enum Filter { All, Attention, Recent, Project };
  Screen page=Face;
  Filter filter=All;
  char project[29]={};
  Roster data;
  bool connected=false;
  int selected=0,top=0,filterTop=0,preview=0;
  eyes::Phase reaction=eyes::Welcome;
  int ids[capacity]={},n=0,projects[capacity]={},np=0;
  int index()const{
    for(int i=0;i<n;++i)if(data.rows[ids[i]].key==selected)return i;
    return -1;
  }
  int position()const{return page==Filters?filterTop:top;}
  int length()const{return page==Filters?3+np:n;}
  static int clampTop(int p,int count){return p<0 || count<=3?0:p>count-3?count-3:p;}
  void reveal(int i){
    if(i<top)top=i;
    if(i>=top+3)top=i-2;
    top=clampTop(top,n);
  }
  void rebuild(){
    n=np=0;
    for(int i=0;i<data.count;i++){
      const Agent &a=data.rows[i];
      if(a.active()){
        int j=0;
        while(j<np && !same(data.rows[projects[j]].project,a.project))++j;
        if(j==np)projects[np++]=i;
      }
      if(filter==Recent ? !a.active() : a.active() &&
         (filter==All || (filter==Attention && a.status==Waiting) ||
          (filter==Project && same(a.project,project))))ids[n++]=i;
    }
    top=clampTop(top,n);filterTop=clampTop(filterTop,np+3);
    if(page==Detail){
      int i=index();
      if(i>=0)reveal(i);
      else if(data.find(selected)<0){page=Agents;selected=0;}
    }
  }
  void install(const Roster &next){
    data=next;connected=true;rebuild();
    if(data.waiting)reaction=eyes::Welcome;
  }
  void disconnect(){
    data.clear();connected=false;page=Face;filter=All;selected=top=filterTop=0;
    reaction=eyes::Welcome;copyLabel(project,"");rebuild();
  }
  void browse(Filter f=All){
    filter=f;page=Agents;top=selected=0;reaction=eyes::Welcome;rebuild();
  }
  void back(){
    if(page==Detail || page==Filters){page=Agents;selected=0;}
    else {page=Face;reaction=eyes::Welcome;}
  }
  bool step(int delta){
    if(page==Face){
      if(delta>0)browse();
      else {preview=(preview+1)%eyes::Count;reaction=eyes::Phase(preview);}
      return true;
    }
    if(page==Detail){
      int i=index();
      if(i<0 || i+delta<0 || i+delta>=n)return false;
      selected=data.rows[ids[i+delta]].key;reveal(i+delta);return true;
    }
    int &p=page==Filters?filterTop:top;
    int next=clampTop(p+delta,length());
    if(next==p)return false;
    p=next;return true;
  }
  Control target(int x,int y)const{
    int dx=x-120,dy=y-120;
    if(dx*dx+dy*dy>layout::touchRadius*layout::touchRadius)return None;
    if(page==Face)return Main;
    if(layout::back.contains(x,y,4,4))return Back;
    if(!connected)return None;
    if(page==Detail)return layout::open.contains(x,y,3,2)?Main:None;
    if(page==Agents && layout::project.contains(x,y,3,4))return Switch;
    if(page==Agents && !n && layout::action.contains(x,y,3,2))return Main;
    for(int i=0;i<3 && position()+i<length();i++)
      if(layout::rows[i].contains(x,y,4,i==0?1:2))return Control(Row1+i);
    return None;
  }
  // Only the explicit detail action returns a session key to the caller.
  int tap(int x,int y){
    Control c=target(x,y);
    if(c==None)return 0;
    if(c==Back){back();return 0;}
    if(page==Face){browse();return 0;}
    if(page==Detail)return selected;
    if(c==Switch){page=Filters;filterTop=0;return 0;}
    if(c==Main){browse(filter==All?Recent:All);return 0;}
    int i=position()+int(c)-int(Row1);
    if(page==Filters){
      if(i>=3)copyLabel(project,data.rows[projects[i-3]].project);
      browse(i<3?Filter(i):Project);
    }else{
      selected=data.rows[ids[i]].key;page=Detail;
    }
    return 0;
  }
};
}
