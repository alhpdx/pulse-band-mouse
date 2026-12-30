#include "MouseBridge/Report.h"
#include <cassert>
#include <cstring>
int main(){
  uint8_t frame[70],out[35];
  memset(frame,'0',70);
  memcpy(frame,"0101ff",6);
  assert(unpack(frame,out) && out[0]==1 && out[1]==1 && int8_t(out[2])==-1);
  frame[1]='2'; assert(!unpack(frame,out));
  frame[1]='0'; frame[2]='8'; frame[3]='0'; assert(!unpack(frame,out));
  frame[2]='0'; frame[60]='z'; assert(!unpack(frame,out));
  memset(frame,'0',70);
  memcpy(frame,"fe0100",6);assert(unpack(frame,out));
  for(auto c='2';c<='4';c++) {frame[3]=c;assert(unpack(frame,out)==(c!='4'));}
  memcpy(frame,"fe0201",6);assert(!unpack(frame,out));
  MouseState s;
  Report r{};
  assert(s.prepare(r,false,0)); s.sent(r,true);
  r={1,0,0,100};
  assert(s.prepare(r,true,102)); s.sent(r,true);
  assert(!s.prepare(r,false,599));
  assert(s.prepare(r,false,600) && !r.buttons);
  s.sent(r,false);
  assert(s.prepare(r,false,601) && !r.buttons);
  s.sent(r,true);
  r={1,10,10,700};
  assert(!s.prepare(r,true,900));
  r={1,0,0,UINT32_MAX-100};
  assert(s.prepare(r,true,2)); s.sent(r,true);
  assert(s.prepare(r,false,400) && !r.buttons);
}
