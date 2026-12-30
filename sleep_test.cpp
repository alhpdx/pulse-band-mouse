#include "MouseBridge/Ink.h"
#include <cassert>
#include <initializer_list>
int main(){
 using B=Button;
 for(uint32_t start:{10u,UINT32_MAX-20,UINT32_MAX-1700}){
  for(bool chord:{false,true}){
   B b;
   if(chord){
    b.poll(true,start-200);b.poll(true,start-170);
    b.poll(false,start-130);b.poll(false,start-100);
   }
   assert(b.poll(true,start)==B::None);
   assert(b.poll(true,start+30)==B::None);
   assert(b.poll(true,start+799)==B::None);
   assert(b.poll(true,start+800)==(chord?B::Scroll:B::Hold));
   assert(b.poll(true,start+2999)==B::None);
   B shortHold=b;
   assert(shortHold.poll(false,start+2999)==B::None);
   assert(shortHold.poll(false,start+3000)==B::None);
   assert(shortHold.poll(false,start+3029)==B::None);
   assert(shortHold.poll(false,start+4000)==B::None && !shortHold.sleeping);
   assert(b.poll(true,start+3000)==B::Sleep && b.sleeping && !b.waiting);
   assert(b.poll(true,start+4000)==B::None);
   assert(b.poll(false,start+5000)==B::None);
  }
 }
 B b;
 b.poll(true,0);b.poll(false,29);
 for(uint32_t t:{30u,3000u,600000u,UINT32_MAX})assert(b.poll(false,t)==B::None);
 b.poll(true,1);b.poll(true,34);assert(b.poll(true,3020)==B::Sleep);
 ReleaseGate gate;
 assert(!gate.ready(false,0) && !gate.ready(false,5000));
 assert(!gate.ready(true,5001) && !gate.ready(true,5080));
 assert(!gate.ready(false,5081) && !gate.ready(true,5082));
 assert(gate.ready(true,5162));
 assert(!gate.ready(false,UINT32_MAX-42) && !gate.ready(true,UINT32_MAX-41));
 assert(!gate.ready(true,37) && gate.ready(true,38));
}
