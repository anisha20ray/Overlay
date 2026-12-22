#pragma once
#include <vector>
#include <cmath>
extern "C" {
#include <hidsdi.h>
}
#pragma comment(lib,"hid.lib")

struct FingerMotion {
 double previous=0,remainder=0;
 ULONGLONG time=0;
 void reset(){time=0;remainder=0;}
 int sample(double y,ULONGLONG now){
  double change=previous-y;
  previous=y;
  bool start=!time||now-time>170||std::abs(change)>.2;
  time=now;
  if(start){remainder=0;return 0;}
  remainder+=change*1850;
  int pixels=int(remainder);
  remainder-=pixels;
  return pixels;
 }
};
struct TouchReports {
 HANDLE device=nullptr;
 std::vector<BYTE> descriptor;
 std::vector<std::pair<USHORT,double>> links;
 FingerMotion motion;
 int remaining=0,active=0;
 double sum=0;
 PHIDP_PREPARSED_DATA data(){return reinterpret_cast<PHIDP_PREPARSED_DATA>(descriptor.data());}
 void reset(){remaining=0;motion.reset();}
 bool open(HANDLE h){
  reset();links.clear();device=nullptr;
  UINT size=0;
  if(GetRawInputDeviceInfoW(h,RIDI_PREPARSEDDATA,nullptr,&size)==UINT(-1)||!size||size>1048576)return false;
  descriptor.resize(size);
  if(GetRawInputDeviceInfoW(h,RIDI_PREPARSEDDATA,descriptor.data(),&size)==UINT(-1))return false;
  HIDP_CAPS caps{};
  if(HidP_GetCaps(data(),&caps)!=HIDP_STATUS_SUCCESS||caps.UsagePage!=13||caps.Usage!=5)return false;
  USHORT n=caps.NumberInputValueCaps;
  std::vector<HIDP_VALUE_CAPS> values(n);
  if(HidP_GetValueCaps(HidP_Input,values.data(),&n,data())!=HIDP_STATUS_SUCCESS)return false;
  for(auto& v:values){
   bool y=v.IsRange?(v.Range.UsageMin<=0x31&&v.Range.UsageMax>=0x31):v.NotRange.Usage==0x31;
   if(y&&v.UsagePage==1&&v.LinkCollection&&v.LogicalMax>v.LogicalMin)
    links.emplace_back(v.LinkCollection,double(v.LogicalMax)-v.LogicalMin);
  }
  device=h;return !links.empty();
 }
 int packet(char* report,ULONG length,ULONGLONG now){
  ULONG count=0;
  if(HidP_GetUsageValue(HidP_Input,13,0,0x54,&count,data(),report,length)!=HIDP_STATUS_SUCCESS)return 0;
  if(count){
   if(count!=2){reset();return 0;}
   remaining=2;active=0;sum=0;
  }
  if(!remaining)return 0;
  for(auto [link,range]:links){
   ULONG y=0,used=16;USAGE pressed[16]{};
   if(HidP_GetUsageValue(HidP_Input,1,link,0x31,&y,data(),report,length)!=HIDP_STATUS_SUCCESS)continue;
   if(HidP_GetUsages(HidP_Input,13,link,pressed,&used,data(),report,length)==HIDP_STATUS_SUCCESS&&
      std::find(pressed,pressed+used,0x42)!=pressed+used){sum+=y/range;++active;}
   if(!--remaining){
    if(active!=2){reset();return 0;}
    return motion.sample(sum/2,now);
   }
  }
  return 0;
 }
};
