#define UNICODE
#define NOMINMAX
#include <windows.h>
#include <atomic>
#include <thread>
#include <cassert>
#include <iostream>
HWND win{};
std::atomic<unsigned> epoch{7};
UINT mods=MOD_SHIFT;
UINT held(){return mods;}
int delivered=0;
unsigned attempts=0,removed=0;
ULONGLONG clockMs=10000;
BOOL fakePost(HWND,UINT m,WPARAM w,LPARAM l){
 assert(m==WM_APP+2&&w==7);delivered+=int(l);return TRUE;
}
HHOOK fakeInstall(int,HOOKPROC,HINSTANCE,DWORD){
 ++attempts;return attempts==1?nullptr:reinterpret_cast<HHOOK>(UINT_PTR(attempts));
}
BOOL fakeRemove(HHOOK){++removed;return TRUE;}
std::atomic<int> waits{0};
DWORD fakeWait(DWORD,const HANDLE*,DWORD,DWORD,DWORD){
 clockMs+=1000;
 ++waits;Sleep(1);return 0;
}
#define PostMessage fakePost
#define SetWindowsHookEx fakeInstall
#define UnhookWindowsHookEx fakeRemove
#define GetTickCount64() clockMs
#define MsgWaitForMultipleObjectsEx fakeWait
#define CallNextHookEx(...) 0
#include "wheel.h"
int main(){
 MSLLHOOKSTRUCT ev{};ev.mouseData=120u<<16;
 auto send=[&](UINT m){return wheelProc(HC_ACTION,m,reinterpret_cast<LPARAM>(&ev));};
 assert(!send(WM_MOUSEWHEEL));wheelGate=MOD_SHIFT;
 assert(send(WM_MOUSEWHEEL)&&delivered==-120);
 assert(send(WM_MOUSEHWHEEL)&&delivered==0);
 mods=0;assert(!send(WM_MOUSEWHEEL));
 startWheel();while(waits<21)Sleep(2);stopWheel();
 assert(attempts>=5&&removed==attempts-1&&!wheelAvailable);
 std::cout<<"Wheel routing and renewal passed\n";
}
