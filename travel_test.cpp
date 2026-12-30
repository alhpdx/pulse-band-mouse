#include <cstdio>
#include <initializer_list>
#include "MouseBridge/Travel.h"
#include <cassert>
int main(){
 for(int dir:{-1,1}){
  Travel wide,reach;
  int prior=0,current=0;
  for(unsigned i=0;i<36;i++){
   Report a{0,int8_t(dir*8),int8_t(i%2?1:-1),i*20},b=a;
   wide.apply(a,0,28);reach.apply(b,0,12);
   assert(a.y==b.y && a.x*dir>=b.x*dir);
   if(i<2)assert(a.x==b.x);
   prior+=b.x*dir;current+=a.x*dir;
  }
  printf("Reach to wide %d: %d -> %d counts\n",dir,prior,current);
  assert(current*10>prior*18);
  Report still{0,0,0,720},back{0,int8_t(-dir*8),0,740};
  wide.apply(still,0,28);wide.apply(back,0,28);
  assert(!still.x && !still.y && back.x==-dir*14);
  for(unsigned i=0;i<12;i++){
   Report r{0,0,int8_t(dir*10),800+i*16};wide.apply(r,0,28);
   if(i==11)assert(r.y==dir*80);
  }
  Report reset{0,0,int8_t(dir*8),1100};wide.apply(reset,0,28);assert(reset.y==dir*14);
  Travel old,t;
  int before=0,after=0;
  for(unsigned i=0;i<36;i++){
   Report a{0,int8_t(dir*8),int8_t(i%2?1:-1),i*20},b=a;
   t.apply(a,0,12);old.apply(b,0,3);
   assert(a.y==b.y && a.x*dir>=b.x*dir);
   before+=b.x*dir;after+=a.x*dir;
  }
  assert(after>2*before);
  printf("Sweep %d: %d -> %d counts\n",dir,before,after);
  Report idle{0,0,0,720},reverse{0,int8_t(-dir*8),0,740};
  t.apply(idle,0,12);t.apply(reverse,0,12);
  assert(!idle.x && !idle.y && reverse.x*dir==-14);
  for(unsigned i=0;i<12;++i){
   Report v{0,10,0,800+i*16};t.apply(v,0,12);
  }
  Report pause{0,8,0,1100};t.apply(pause,0,12);assert(pause.x==14);
 }
 for(int gain: {0,2,3,12,28}){
  for(int x=-127;x<=127;++x)for(int y=-127;y<=127;++y){
   Travel t;
   Report r{0,int8_t(x),int8_t(y),200};
   t.apply(r,0,gain);
   assert(r.x*x>=x*x && r.y*y>=y*y);
   assert(r.x>=-127 && r.y>=-127 && r.x-x<=8 && x-r.x<=8 && r.y-y<=8 && y-r.y<=8);
   if(!gain)assert(r.x==x && r.y==y);
   for(int edge=1;edge<=3;++edge){
    Report pinch{uint8_t(edge&1),int8_t(x),int8_t(y),216};
    t.apply(pinch,edge>>1,gain);
    assert(pinch.x==x && pinch.y==y && pinch.buttons==(edge&1));
   }
  }
  Travel t;
  int sum=0;
  for(unsigned i=0;i<100;++i){
   Report r{0,1,-1,16*i};
   t.apply(r,0,gain);sum+=r.x;assert(r.y==-r.x);
  }
  if(gain<12)assert(sum==100+25*gain);
  Report a{0,1,0,1600},b{0,1,0,1900},c{0,-1,0,1916};
  t.apply(a,0,gain);t.apply(b,0,gain);t.apply(c,0,gain);
  assert(b.x==1 && c.x==-1);
 }
}
