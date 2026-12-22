#pragma once
#include <algorithm>
inline RECT workArea(HWND h){
 POINT p{};GetCursorPos(&p);
 MONITORINFO info{sizeof(info)};
 GetMonitorInfo(h?MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST):MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&info);
 return info.rcWork;
}
inline RECT fit(RECT r,RECT area){
 LONG w=std::min(r.right-r.left,area.right-area.left);
 LONG h=std::min(r.bottom-r.top,area.bottom-area.top);
 LONG x=std::clamp(r.left,area.left,area.right-w),y=std::clamp(r.top,area.top,area.bottom-h);
 return {x,y,x+w,y+h};
}
inline int corner(RECT r,POINT p){
 bool left=p.x<12,right=p.x>=r.right-12;
 if(p.y<12)return left?HTTOPLEFT:right?HTTOPRIGHT:0;
 if(p.y>=r.bottom-12)return left?HTBOTTOMLEFT:right?HTBOTTOMRIGHT:0;
 return 0;
}
