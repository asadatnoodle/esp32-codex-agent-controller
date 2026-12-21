#pragma once
#include <stdint.h>

namespace dial {
enum Screen { Home, Agents, Projects, Inbox, Request, More, Receipt, Chats, Chat };
enum State { Working, Waiting, Blocked, Done, Idle };
struct Task {
  int project;
  const char *name;
  State state;
  const char *status, *question, *action, *result;
  int later = 0;
  Task(int p, const char *n, State s, const char *status, const char *q = "",
       const char *action = "", const char *result = "")
    : project(p), name(n), state(s), status(status), question(q), action(action), result(result) {}
  bool needs() const { return state == Waiting || state == Blocked; }
};
constexpr int taskCount = 10, maxChats = 12;
const char *const projects[] = {"Duo","SAEE Rounds","Uno"};
const char *const screens[] = {"home","agents","projects","inbox","request","more","receipt","chats","chat"};

struct Dial {
  Task tasks[taskCount] = {
    {0,"Checkout speed",Working,"Timing cart requests"},
    {0,"Checkout tests",Waiting,"Needs permission","Run the checkout tests on Dev?","Allow once","Running tests"},
    {0,"Product sync",Blocked,"Connection failed","Shopify timed out. Retry the sync?","Retry","Retrying sync"},
    {0,"Refund rules",Working,"Checking refunds","Run refund tests on Dev?","Run tests","Testing refunds"},
    {0,"Search ranking",Done,"12 checks passed"},
    {1,"Watch timer",Waiting,"Needs a decision","Keep the timer running when locked?","Keep going","Keep running"},
    {1,"Rest alerts",Working,"Testing haptics","Test the shorter alert?","Test it","Testing alerts"},
    {1,"Round history",Done,"Build passed"},
    {2,"Local setup",Working,"Checking services","Retry the local setup?","Retry","Checking setup"},
    {2,"Import data",Idle,"Ready"}
  };
  Screen page = Home, origin = Agents;
  int selected = 1, project = 0, remembered[3] = {1,5,8};
  int extra = 0, deferred = 0, chat = 0, chats = 0;
  const char *receipt = "";
  Task& task() { return tasks[selected]; }
  void select(int id) {
    selected = id;
    project = task().project;
    remembered[project] = id;
  }
  int rank(int id) const {
    const Task &t = tasks[id];
    if (t.later) return 100 + t.later;
    if (t.state == Blocked) return 0;
    return id == 1 ? 1 : id == 5 ? 2 : id+3;
  }
  int list(int *out, bool queue) const {
    int n=0;
    for(int i=0;i<taskCount;i++) {
      if(queue ? !tasks[i].needs() : tasks[i].project!=project) continue;
      int j=n++;
      while(queue && j>0 && rank(out[j-1])>rank(i)) {out[j]=out[j-1];--j;}
      out[j]=i;
    }
    return n;
  }
  int waiting() const { int ids[taskCount]; return list(ids,true); }
  int next() const { int ids[taskCount]; return list(ids,true) ? ids[0] : -1; }
  void step(int d) {
    if(page==Projects) select(remembered[(project+d+3)%3]);
    if(page==Chats && chats) chat=(chat+d+chats)%chats;
    if(page!=Agents && page!=Inbox) return;
    int ids[taskCount], n=list(ids,page==Inbox);
    for(int i=0;i<n;i++) if(ids[i]==selected){ select(ids[(i+d+n)%n]);return; }
  }
  void review(Screen from) { origin=from;page=Request; }
  void back() {
    switch(page) {
      case More: page=Request;break;
      case Request: page=origin;break;
      case Projects: case Receipt: page=Agents;break;
      case Chat: page=Chats;break;
      default: page=Home;
    }
  }
  void arrive() {
    const int ids[]={3,6,8};
    if(extra==3) return;
    Task &a=tasks[ids[extra++]];
    a.state=Waiting;a.status="Needs input";
  }
  enum Choice { Accept, Decline, Later, Mac };
  void answer(Choice c) {
    Task &a=task();
    if(!a.needs()) return;
    if(c==Later || c==Mac) {
      a.later=++deferred;
      receipt=c==Later ? "Deferred" : "Mac handoff (demo)";
    } else {
      a.later=0;
      if(c==Decline && selected!=5){
        a.status=a.state==Blocked ? "Retry skipped" : "Denied";
        a.state=Idle;
      } else {
        a.state=Working;
        a.status=c==Decline ? "Pause on lock" : a.result;
      }
      receipt=a.status;
    }
    page=Receipt;
  }
  void resetDemo() {
    int n=chats, index=chat;
    *this=Dial();
    chats=n; chat=index;
  }
  // Returns a chat index only for an explicit tap on the Mac detail button.
  int tap(int x,int y) {
    const int first=next();
    const bool left=x<114, right=x>125;
    switch(page){
      case Home:
        if(y<47) page=Chats;
        else if(y>=85 && y<151) {
          if(first>=0){select(first);review(Inbox);} else page=Agents;
        } else if(y>=154 && y<201) {
          if(left) {if(first>=0){select(first);page=Inbox;}else resetDemo();}
          if(right) page=Agents;
        }
        break;
      case Agents: case Inbox: case Projects: case Chats:
        if(y<49){if(page==Agents)page=Projects;else back();}
        else if(y>187) page=(page==Inbox)?Agents:Home;
        else if(y<87) step(-1);
        else if(y>151) step(1);
        else if(page==Projects) page=Agents;
        else if(page==Chats) {if(chats)page=Chat;}
        else review(page);
        break;
      case Request:
        if(y<54) back();
        else if(y>=189) page=Home;
        else if(y>=140 && y<186) {
          if(!task().needs()){
            if(task().state==Done){task().state=Idle;task().status="Read";}
            back();
          } else if(left) page=More;
          else if(right) answer(Accept);
        }
        break;
      case More:
        if(y<46) back();
        else if(x>=34 && x<=206 && y>=70 && y<193)
          answer(y<111?Later:y<153?Mac:Decline);
        break;
      case Receipt:
        if(y<52 || y>=189)page=Home;
        else if(y>=140 && y<186) {
          if(first<0 || left)page=Agents;
          else if(right) {select(first);if(task().later)page=Inbox;else review(Inbox);}
        }
        break;
      case Chat:
        if(y<52)back();
        else if(y>=193)page=Home;
        else if(y>=142 && y<=186 && x>=40 && x<=200 && chat<chats) return chat;
        break;
    }
    return -1;
  }
};
} // namespace dial
