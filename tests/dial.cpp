#include "../src/dial.h"
#include <cassert>
using namespace dial;

int main() {
  Dial d;
  assert(d.page==Home && d.next()==2 && d.waiting()==3);
  d.tap(165,175);
  assert(d.page==Agents && d.selected==1);
  d.tap(120,115);
  d.arrive();
  assert(d.page==Request && d.selected==1 && d.waiting()==4);
  d.tap(120,164);
  assert(d.page==Request); // gap between actions
  d.tap(167,164);
  assert(d.page==Receipt && d.tasks[1].state==Working && d.waiting()==3);
  d.tap(167,164);
  assert(d.page==Request && d.selected==2);
  d.tap(67,164);
  d.tap(118,90);
  assert(d.page==Receipt && d.waiting()==3 && d.next()==5);
  d.tap(167,164);d.tap(67,164);d.tap(114,172);
  assert(d.tasks[5].state==Working && d.waiting()==2);
  d.tap(167,164);d.tap(67,164);d.tap(114,172);
  assert(d.tasks[3].state==Idle && d.waiting()==1);
  d.tap(167,164);
  assert(d.page==Inbox && d.selected==2);
  d.tap(123,122);d.tap(164,165);
  assert(d.waiting()==0 && d.tasks[2].state==Working);
  d.tap(120,208);d.tap(80,174);
  assert(d.waiting()==3 && d.page==Home);
  d.tap(164,176);d.step(-1);d.tap(120,31);d.step(1);
  assert(d.page==Projects && d.project==1);
  d.step(-1);d.tap(120,120);
  assert(d.page==Agents && d.selected==0);
  d.back();d.tap(120,120);d.tap(70,166);d.tap(120,134);
  assert(d.tasks[2].later && d.waiting()==3);
  d.chats=2;d.page=Home;d.tap(100,27);d.step(1);
  assert(d.page==Chats && d.chat==1);
  d.tap(100,120);
  assert(d.page==Chat && d.tap(120,166)==1);
}
