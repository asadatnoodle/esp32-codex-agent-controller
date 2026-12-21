#pragma once
#include <stdint.h>
#include "layout.h"
#include "eyes.h"

namespace dial {
enum Screen { Face, Agents, Filters, Detail, Request, Options, Receipt };
const char *const screens[]={"home","agents","filters","detail","request","options","receipt"};
constexpr int capacity=96;
enum Status { Quiet, Thinking, Working, Waiting, Blocked, Done, Stopped, Failed, Permission };
const char *const labels[]={"Inactive","Thinking","Working","Needs you","Error","Finished","Stopped","Failed","Needs you"};
struct Agent {
  int key=0, status=0;
  char project[29]={}, title[61]={}, activity[109]={};
  bool needs() const {return status==Waiting || status==Permission;}
  bool active() const {return (status>=Thinking && status<=Blocked) || needs();}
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
    if(key<=0 || status<0 || status>Permission || count>=capacity || find(key)>=0 ||
       !*project || !*title || !*activity)return false;
    Agent &a=rows[count++];
    a.key=key;a.status=status;
    copyLabel(a.project,project);copyLabel(a.title,title);copyLabel(a.activity,activity);
    active+=a.active();waiting+=a.needs();
    return true;
  }
  void clear(){
    for(int i=0;i<count;i++)rows[i]=Agent{};
    count=active=waiting=0;phase=eyes::Welcome;
  }
};
struct Dial {
  enum Control { None, Back, Switch, Main, Row1, Row2, Row3, Next, More };
  enum Decision { NoDecision, Allow, Deny, Later, HandOff, Expired, Sending };
  Decision result=NoDecision,send=NoDecision;
  int queue[capacity]={},waiting=0;
  bool fromList=false;
  int rank(int key)const{
    for(int i=0;i<waiting;++i)if(queue[i]==key)return i;
    return -1;
  }
  void updateQueue(const Roster &next){
    int kept=0;
    for(int i=0;i<waiting;++i){
      int j=next.find(queue[i]);
      if(j>=0 && next.rows[j].needs())queue[kept++]=queue[i];
    }
    waiting=kept;
    for(int i=0;i<next.count;++i)
      if(next.rows[i].needs() && rank(next.rows[i].key)<0)queue[waiting++]=next.rows[i].key;
  }
  int nextKey()const{
    for(int i=0;i<waiting;++i)if(queue[i]!=selected)return queue[i];
    return 0;
  }
  void request(int key,bool list=false){
    fromList=list;selected=key;page=Request;result=NoDecision;
  }
  void receipt(Decision answer){
    result=answer;page=Receipt;
    int i=rank(selected);
    if(i>=0 && (answer==Later || answer==HandOff)){
      for(;i+1<waiting;++i)queue[i]=queue[i+1];
      queue[i]=selected;
    }
  }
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
         (filter==All || (filter==Attention && a.needs()) ||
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
    bool finished=false;
    if(connected)for(int i=0;i<next.count;++i){
      int j=data.find(next.rows[i].key);
      if(next.rows[i].status==Done && j>=0 && data.rows[j].active())finished=true;
    }
    updateQueue(next);
    if((page==Request || page==Options) && rank(selected)<0)receipt(Expired);
    data=next;connected=true;rebuild();
    if(page==Detail && rank(selected)>=0)request(selected,true);
    if(waiting || data.phase==eyes::Concerned)reaction=eyes::Welcome;
    else if(finished && page==Face)reaction=eyes::Happy;
  }
  void disconnect(){
    waiting=0;result=send=NoDecision;fromList=false;
    data.clear();connected=false;page=Face;filter=All;selected=top=filterTop=0;
    reaction=eyes::Welcome;copyLabel(project,"");rebuild();
  }
  void browse(Filter f=All){
    filter=f;page=Agents;top=selected=0;reaction=eyes::Welcome;rebuild();
  }
  void back(){
    if(page==Options){page=Request;return;}
    if(page==Detail || page==Filters || (page==Request && fromList)){page=Agents;selected=0;}
    else {page=Face;reaction=eyes::Welcome;selected=0;}
  }
  bool step(int delta){
    if(page==Face){
      if(delta>0)browse();
      else if(!waiting){preview=(preview+1)%eyes::Count;reaction=eyes::Phase(preview);}
      return true;
    }
    if(page==Receipt)return false;
    if(page==Request || page==Options){
      if(waiting<2)return false;
      request(queue[(rank(selected)+delta+waiting)%waiting],fromList);return true;
    }
    if(page==Detail){
      int i=index();
      if(i<0 || i+delta<0 || i+delta>=n)return false;
      selected=data.rows[ids[i+delta]].key;reveal(i+delta);
      if(rank(selected)>=0)request(selected,true);
      return true;
    }
    int &p=page==Filters?filterTop:top;
    int next=clampTop(p+delta,length());
    if(next==p)return false;
    p=next;return true;
  }
  Control target(int x,int y)const{
    int dx=x-120,dy=y-120;
    if(dx*dx+dy*dy>layout::touchRadius*layout::touchRadius)return None;
    if(page==Face)return waiting && y>=197 && dx>=-36 && dx<=36?Switch:Main;
    if(page==Receipt)return result!=Sending && layout::proceed.contains(x,y,4,2)?Main:None;
    if(layout::back.contains(x,y,4,4))return Back;
    if(!connected)return None;
    if(page==Request || page==Options){
      if(waiting>1 && layout::count.contains(x,y,4,4))return Next;
      if(page==Request){
        if(layout::primary.contains(x,y,3,2))return Main;
        if(layout::more.contains(x,y,4,3))return More;
      }else for(int i=0;i<3;i++)
        if(layout::choices[i].contains(x,y,3,2))return Control(Row1+i);
      return None;
    }
    if(page==Detail)return layout::open.contains(x,y,3,2)?Main:None;
    if(page==Agents && layout::project.contains(x,y,3,4))return Switch;
    if(page==Agents && !n && layout::action.contains(x,y,3,2))return Main;
    for(int i=0;i<3 && position()+i<length();i++)
      if(layout::rows[i].contains(x,y,4,i==0?1:2))return Control(Row1+i);
    return None;
  }
  // The caller must independently require a physical touch for any Mac action.
  int tap(int x,int y){
    send=NoDecision;
    Control c=target(x,y);
    if(c==None)return 0;
    if(c==Back){back();return 0;}
    if(page==Face){if(waiting && c==Main)request(queue[0]);else browse();return 0;}
    if(page==Receipt){int key=nextKey();if(key)request(key);else back();return 0;}
    if(page==Detail){send=HandOff;return selected;}
    if(page==Request || page==Options){
      if(c==Next){step(1);return 0;}
      int j=data.find(selected);
      if(j<0 || !data.rows[j].needs())return 0;
      bool canDecide=data.rows[j].status==Permission;
      if(c==More){if(canDecide)page=Options;else receipt(Later);return 0;}
      if(c==Row2){receipt(Later);return 0;}
      if(c==Row1 || !canDecide)send=HandOff;
      else send=c==Main?Allow:Deny;
      return selected;
    }
    if(c==Switch){page=Filters;filterTop=0;return 0;}
    if(c==Main){browse(filter==All?Recent:All);return 0;}
    int i=position()+int(c)-int(Row1);
    if(page==Filters){
      if(i>=3)copyLabel(project,data.rows[projects[i-3]].project);
      browse(i<3?Filter(i):Project);
    }else{
      selected=data.rows[ids[i]].key;
      if(rank(selected)>=0)request(selected,true);else page=Detail;
    }
    return 0;
  }
};
}
