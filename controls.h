#pragma once
#include <algorithm>
struct TapGuard {
 unsigned count=0;
 unsigned long long until=0;
 bool expire(unsigned long long now){
  if(count&&now>until){count=0;return true;}
  return false;
 }
 bool accept(bool active,unsigned long long now,unsigned taps=3,int seconds=4){
  expire(now);
  if(!active){count=0;return true;}
  if(!count)until=now+seconds*1000;
  if(++count<taps)return false;
  count=0;return true;
 }
};
constexpr int opacityByte(int pct){return (std::clamp(pct,22,100)*255+50)/100;}
constexpr long minWidth=440;
