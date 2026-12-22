#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <iostream>
#include <cassert>
#include "touchpad.h"
int main(){
 FingerMotion motion;
 assert(!motion.sample(.6,100));
 assert(motion.sample(.5,115)>0);
 assert(motion.sample(.6,125)<0);
 assert(!motion.sample(.7,800));
 assert(!motion.sample(.2,810));
 std::cout<<"Motion tests passed\n";
 UINT count=0;
 GetRawInputDeviceList(nullptr,&count,sizeof(RAWINPUTDEVICELIST));
 std::vector<RAWINPUTDEVICELIST> devices(count);
 if(GetRawInputDeviceList(devices.data(),&count,sizeof(RAWINPUTDEVICELIST))==UINT(-1))return 0;
 int pads=0;
 for(auto& d:devices)if(d.dwType==RIM_TYPEHID){
  TouchReports reports;
  if(reports.open(d.hDevice)){++pads;
   HIDP_CAPS caps{};HidP_GetCaps(reports.data(),&caps);
   if(reports.links.size()==1){
    auto [link,range]=reports.links.front();
    for(unsigned id=0;id<256;++id){
     std::vector<char> bytes(caps.InputReportByteLength);
     auto p=bytes.data();ULONG size=ULONG(bytes.size());
     if(HidP_InitializeReportForID(HidP_Input,BYTE(id),reports.data(),p,size)!=HIDP_STATUS_SUCCESS)continue;
     auto set=[&](USHORT page,USHORT collection,USHORT usage,ULONG value){
      return HidP_SetUsageValue(HidP_Input,page,collection,usage,value,reports.data(),p,size)==HIDP_STATUS_SUCCESS;
     };
     if(!set(13,0,0x54,2)||!set(1,link,0x31,ULONG(range/2)))continue;
     ULONG n=1;USAGE tip=0x42;
     if(HidP_SetUsages(HidP_Input,13,link,&tip,&n,reports.data(),p,size)!=HIDP_STATUS_SUCCESS)continue;
     assert(!reports.packet(p,size,500));
     assert(set(13,0,0x54,0));assert(!reports.packet(p,size,500));
     assert(set(13,0,0x54,2));assert(set(1,link,0x31,ULONG(range*.45)));
     assert(!reports.packet(p,size,515));assert(set(13,0,0x54,0));
     int result=reports.packet(p,size,515);
     std::cout<<"Synthetic two-finger delta: "<<result<<"\n";if(result<=0)return 2;
     break;
    }
   }std::cout<<"Y links: "<<reports.links.size()<<"\n";}
 }
 std::cout<<"Devices visible: "<<count<<" compatible pads: "<<pads<<"\n";
}
