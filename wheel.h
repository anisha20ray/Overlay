#pragma once
#include <thread>
#include <atomic>
inline std::atomic<UINT> wheelGate{0};
inline std::atomic<bool> wheelAvailable{false};
inline std::jthread wheelThread;
inline std::atomic<ULONGLONG> hookAt{0};
inline thread_local ULONGLONG lastWheel=0;

// Never call WebView2 or wait for the UI from the hook thread.
inline LRESULT CALLBACK wheelProc(int code,WPARAM msg,LPARAM lp){
 if(code==HC_ACTION&&(msg==WM_MOUSEWHEEL||msg==WM_MOUSEHWHEEL)){
  lastWheel=GetTickCount64();
  UINT mods=wheelGate.load();
  if(mods&&held()==mods){
   int d=short(HIWORD(reinterpret_cast<MSLLHOOKSTRUCT*>(lp)->mouseData));
   if(d)hookAt=lastWheel;
   if(d&&PostMessage(win,WM_APP+2,epoch.load(),msg==WM_MOUSEWHEEL?-d:d))return 1;
  }
 }
 return CallNextHookEx(nullptr,code,msg,lp);
}
inline void startWheel(){
 wheelThread=std::jthread([](std::stop_token stop){
  HHOOK hook=nullptr;
  ULONGLONG renewed=0;
  while(!stop.stop_requested()){
   auto now=GetTickCount64();
   // Windows can silently drop a hook. Replace it after idle periods,
   // keeping the previous registration until a replacement succeeds.
   if(!hook||(now-renewed>=5000&&now-lastWheel>=1500)){
    auto next=SetWindowsHookEx(WH_MOUSE_LL,wheelProc,GetModuleHandle(nullptr),0);
    if(next){
     if(hook)UnhookWindowsHookEx(hook);
     hook=next;
    }
    renewed=now;
    wheelAvailable=hook!=nullptr;
   }
   MsgWaitForMultipleObjectsEx(0,nullptr,hook?100:500,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
   MSG m;
   while(PeekMessage(&m,nullptr,0,0,PM_REMOVE))DispatchMessage(&m);
  }
  if(hook)UnhookWindowsHookEx(hook);
  wheelAvailable=false;
 });
}
inline void stopWheel(){
 wheelGate=0;
 wheelThread.request_stop();
 if(wheelThread.joinable())wheelThread.join();
}
