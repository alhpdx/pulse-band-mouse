#include <initializer_list>
#include "MouseBridge/UsbMotion.h"
#include <cassert>
int main(){
  for(int scale:{1,3,5})for(int d:{0,12,24,36,48})for(bool q:{true,false})
  for(int x=-127;x<=127;x++)for(int edge=0;edge<4;edge++){
    Report r{uint8_t(edge&1),int8_t(x),int8_t(-x),100};
    UsbMotion m;
    m.begin(r,edge>>1,q,x<0?-d:d,scale);
    int sx=0,sy=0;
    assert(m.steps>=1 && m.steps<=5);
    if(edge==1||edge==2)assert(m.steps==1);
    while(m.steps){
      auto a=m.pop(100);
      assert(a.buttons==r.buttons && a.x*x>=0 && a.y*x<=0);
      sx+=a.x;sy+=a.y;
    }
    assert(sy==-x);
    if(edge||d<=12||scale==1)assert(sx==x);
    else if(d>=36)assert(sx==x*scale);
    else assert(sx==x*(scale+1)/2);
  }
  for(int x=-127;x<=127;++x)for(int y=-127;y<=127;++y){
    UsbMotion m;
    Report r{1,int8_t(x),int8_t(y),100};
    m.begin(r,1,false);
    int n=m.steps,sx=0,sy=0;
    assert(n>=1 && n<=5);
    while(m.steps){
      auto a=m.pop(100);
      assert(a.buttons==1 && a.x*x>=0 && a.y*y>=0);
      assert(a.x>=-26 && a.x<=26 && a.y>=-26 && a.y<=26);
      sx+=a.x;sy+=a.y;
    }
    assert(sx==x && sy==y);
    m.begin(r,0,false);assert(m.steps==1);
    m.begin(r,1,true);assert(m.steps==1);
    r.buttons=0;m.begin(r,1,false);assert(m.steps==1);
  }
}
