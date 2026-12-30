#include "MouseBridge/Policy.h"
#include <cassert>
#include <initializer_list>
int main(){
 for(uint32_t t:{0u,UINT32_MAX-13u,UINT32_MAX-100000u}){
 PulsePolicy p;p.reset(t,false);
 assert(!p.switchRole(t+14999,false,false,false));assert(p.switchRole(t+15000,false,false,false));
 p.reset(t,false);assert(!p.switchRole(t+14999,true,true,false));
 assert(!p.switchRole(t+29998,false,false,false));assert(p.switchRole(t+29999,false,false,false));
 p.reset(t,false);assert(!p.switchRole(t+59999,true,false,false));assert(p.switchRole(t+60000,true,false,false));
 p.reset(t,false);assert(!p.switchRole(t+99888,true,true,false));assert(!p.switchRole(t+108000,true,false,false));
 p.reset(t,true);assert(!p.switchRole(t+180001,true,false,true));assert(!p.switchRole(t+360000,true,false,false));
 assert(!p.switchRole(t+360001,true,true,false));assert(p.switchRole(t+540001,true,false,false));
 p.reset(t,false);assert(!p.switchRole(t+1,false,false,false));
 }
}
