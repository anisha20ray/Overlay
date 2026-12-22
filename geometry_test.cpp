#define NOMINMAX
#include <windows.h>
#include <cassert>
#include "geometry.h"
#include "controls.h"
int main(){
 TapGuard guard;
 assert(guard.accept(false,0));
 assert(!guard.accept(true,100)&&!guard.accept(true,200));
 assert(!guard.accept(true,4101)&&guard.count==1);
 assert(!guard.accept(true,4300)&&guard.accept(true,8101));
 assert(guard.count==0);
 assert(opacityByte(0)==56&&opacityByte(22)==56&&opacityByte(110)==255);
 assert(minWidth==440);
 RECT area{-1920,0,0,1040};
 auto r=fit({-400,-20,500,630},area);
 assert(r.left==-900&&r.top==0&&r.right==0&&r.bottom==650);
 RECT box{0,0,900,650};
 assert(corner(box,{0,0})==HTTOPLEFT&&corner(box,{899,0})==HTTOPRIGHT);
 assert(corner(box,{899,649})==HTBOTTOMRIGHT&&corner(box,{0,649})==HTBOTTOMLEFT);
 assert(!corner(box,{0,250})&&!corner(box,{450,0}));
 auto tiny=fit(box,{0,0,500,300});
 assert(tiny.right==500&&tiny.bottom==300);
}
