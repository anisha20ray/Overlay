#include <windows.h>
#include <windowsx.h>
#include <fstream>
#include <mutex>
#include <deque>
#include "api.h"
#include "geometry.h"
#include "controls.h"
#include "shortcuts.h"
#include "sarvam.h"
namespace fs=std::filesystem;
HWND win{};
fs::path root,base;
std::wstring wide(const std::string& str){
 int n=MultiByteToWideChar(CP_UTF8,0,str.data(),int(str.size()),nullptr,0);
 std::wstring out(n,0);
 if(n)MultiByteToWideChar(CP_UTF8,0,str.data(),int(str.size()),out.data(),n);
 return out;
}
std::string load(const char* name){
 std::ifstream f(base/name,std::ios::binary);
 if(!f)throw std::runtime_error("asset");
 return std::string(std::istreambuf_iterator<char>(f),{});
}
#include "browser.h"
#include "capture.h"
std::wstring message=L"Ready",source=L"Inside",url;
bool through=false,local=false,processing=false,excluded=false;
ULONGLONG scrollUntil=0;
int alpha=255,delta=0,pct=100;
TapGuard guardOff;
ULONGLONG exitAt=0;
bool asking=false;
int secondsLeft=0;
void syncControls(){phoneControls(pct,guardOff.count);InvalidateRect(win,nullptr,FALSE);}
ULONGLONG started=0;
std::string pending;
int pendingRequest=0;
void phoneAudioSource(bool);
bool phoneSarvam=false;
bool sarvamSession=false,sarvamSend=false;
unsigned sarvamJob=0;
std::string sarvamText;
int sarvamRequest=0;
void cancelSarvam(bool disarm=false){
 ++sarvamJob;
 sarvamSession=sarvamSend=false;sarvamText.clear();
 sarvam::cancel();
 if(disarm)sarvam::stopMic();
}
struct Command{unsigned stamp;std::string op;int amount;std::string text;};
std::mutex guard;
std::deque<Command> queue;
void enqueue(unsigned stamp,std::string op,int n,std::string text){
 std::lock_guard lock(guard);
 if(op=="phone"&&!queue.empty()&&queue.back().op==op&&queue.back().stamp==stamp){
  queue.back().amount=std::clamp(queue.back().amount+n,-1200,1200);return;
 }
 if(op=="sarvamDraft"&&!queue.empty()&&queue.back().op==op&&queue.back().amount==n){
  queue.back().text=std::move(text);return;
 }
 if(queue.size()<32||op=="result"||op.starts_with("sarvam"))queue.push_back({stamp,op,n,std::move(text)});
}
void repaint(){InvalidateRect(win,nullptr,FALSE);}
void status(std::wstring s){
 if(s.starts_with(L"Sent #")){phoneSent(_wtoi(s.c_str()+6));s=L"Send clicked";}
 if(s==L"Scroll: Inside"){source=L"Inside";repaint();return;}
 if((local||processing||(sarvamSession&&(s==L"Ready"||s==L"Listening")))||s==message)return;
 message=s;phoneStatus(s);repaint();
}
void endTyping(bool);
void resetPage(){
 cancelSarvam(true);
 endTyping(true);
 asking=false;
 ++epoch;ready=scrollBusy=pollBusy=false;delta=0;
 if(local)cancelRecording();
 local=false;pending.clear();
}
void scroll(int n,const wchar_t* from){
 if(!trusted())return;
 delta=std::clamp(delta+n,-1400,1400);
 if(wcscmp(from,L"Touchpad")==0||wcscmp(from,L"Phone")==0||wcscmp(from,L"Keyboard")==0){if(!scrollUntil)repaint();scrollUntil=GetTickCount64()+750;}
 if(source!=from){source=from;repaint();}
}
void show(bool visible){
 if(controller)controller->put_IsVisible(visible&&!toolsPage);
 ShowWindow(win,visible?SW_SHOWNOACTIVATE:SW_HIDE);
 phoneVisible(IsWindowVisible(win)!=FALSE);
}
void moveTo(RECT r){
 r=fit(r,workArea(win));
 SetWindowPos(win,HWND_TOPMOST,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOACTIVATE);
 layout();
}
#include "tools_panel.h"
void action(std::string op,std::string text={},int requestId=0){
 if(op=="audioSource"){
  if(!sarvamSession&&!local&&!processing&&message!=L"Listening"&&message!=L"Starting mic"){
   phoneSarvam=text=="Sarvam";phoneAudioSource(phoneSarvam);repaint();
  }
  return;
 }
 if(op=="phoneListen")op=phoneSarvam?"sarvamListen":"listen";
 if(sarvamSession&&op=="askAI"){
  sarvamSend=true;sarvamText=std::move(text);sarvamRequest=requestId;
  sarvam::lookback=opt("sarvamLookback");sarvam::ending=true;sarvam::cv.notify_one();
  status(L"Finalizing Sarvam");return;
 }
 if(sarvamSession&&(op=="clear"||op=="emergencyHide"||op=="toggleVisibility"))cancelSarvam(true);
 if(sarvamSession&&(op=="draft"||op=="typing"||op=="listen"))return;
 if(op=="sarvamListen"||(op=="localWhisper"&&settings["whisperBackend"]=="Sarvam")){
  if(sarvamSession){
   sarvam::lookback=opt("sarvamLookback");sarvam::ending=true;sarvam::cv.notify_one();
   status(L"Finalizing Sarvam");return;
  }
  if(!trusted()||!IsWindowVisible(win)||toolsPage||local||processing)return;
  if(message==L"Listening"||message==L"Preparing"||message==L"Starting mic")return;
  auto secret=sarvam::key();
  if(secret.empty()){status(L"Set Sarvam key in Tools");return;}
  if(!sarvam::startMic()){status(L"Check microphone");return;}
  sarvam::lookback=opt("sarvamLookback");
  unsigned job=++sarvamJob;
  if(!sarvam::start(std::move(secret),wide(settings["sarvamModel"].get<std::string>()),
     wide(settings["sarvamLanguage"].get<std::string>()),wide(settings["sarvamStream"].get<std::string>()),
     [stamp=epoch.load(),job](auto kind,int,auto draft){enqueue(stamp,kind,int(job),std::move(draft));})){
   status(L"Sarvam is busy");return;
  }
  endTyping(true);run("draftCommit");started=GetTickCount64();
  sarvamSession=true;status(L"Sarvam listening");return;
 }
 if(op=="keyboardRemote"){endTyping();remote=!remote;refreshKeys();return;}
 if(op=="tools"){if(!through&&!exitAt)panel(!toolsPage);return;}
 if(op=="cancelExit"){exitAt=0;phoneExit(0);repaint();return;}
 if(op=="typing"){startTyping();return;}
 if(op=="exitTyping"){endTyping();return;}
 if(op=="widthPlus"||op=="widthMinus"||op=="heightPlus"||op=="heightMinus"){
  text=std::string(op.starts_with("width")?"w":"h")+(op.ends_with("Plus")?"+":"-");op="resize";
 }
 if(op=="toggleVisibility"||op=="emergencyHide"||op=="toggleClickThrough")endTyping();
 if(op=="emergencyHide"&&toolsPage)panel(false);
 if(op=="clear")endTyping(true);
 if(op=="askAI"){
  laptop.clear();
  if(typing&&settings.at("autoExitTyping").get<bool>())endTyping();
 }
 if(op=="draft"||op=="listen"||op=="localWhisper")endTyping(true);
 if((op=="toggleVisibility"||op=="emergencyHide")&&exitAt){exitAt=0;phoneExit(0);repaint();}
 if(op=="toggleVisibility")show(!IsWindowVisible(win));
 else if(op=="emergencyHide"){
  show(false);openView(0);
 }else if(op=="toggleClickThrough"){
  if(exitAt)return;
  asking=false;
  if(!guardOff.accept(through,GetTickCount64(),opt("offTaps"),opt("tapSeconds"))){syncControls();return;}
  syncControls();
  through=!through;phoneThrough(through);
  auto style=GetWindowLongPtr(win,GWL_EXSTYLE);
  SetWindowLongPtr(win,GWL_EXSTYLE,through?style|WS_EX_TRANSPARENT:style&~WS_EX_TRANSPARENT);
  repaint();
 }else if(op=="resize"&&text.size()==2){
  RECT r;GetWindowRect(win,&r);
  LONG n=text[1]=='+'?opt("resize"):-opt("resize");
  if(text[0]=='w')r.right=std::max(r.left+minWidth,r.right+n);
  else r.bottom=std::max(r.top+340,r.bottom+n);
  moveTo(r);
 }else if(op=="draft"&&trusted()){
  run("draft",text);
 }else if(op=="clear"&&trusted()){
  if(local){cancelRecording();local=false;}
  if(processing){++epoch;processing=false;pollBusy=scrollBusy=false;}
  pending.clear();run("clear");
 }else if(op=="shot"&&trusted()&&IsWindowVisible(win)&&!processing){
  static ULONGLONG next=0;
  if(GetTickCount64()<next)return;
  next=GetTickCount64()+1200;
  auto image=captureMonitor(win,BYTE(alpha));
  if(image.empty()){status(L"Check attachment");return;}
  run("shot",std::move(image));
 }else if(op.starts_with("move")){
  RECT r;GetWindowRect(win,&r);
  OffsetRect(&r,op=="moveRight"?opt("movement"):op=="moveLeft"?-opt("movement"):0,op=="moveDown"?opt("movement"):op=="moveUp"?-opt("movement"):0);
  moveTo(r);
 }else if(op.starts_with("opacity")){
  pct=std::clamp(op=="opacity"?atoi(text.c_str()):pct+(op=="opacityUp"?opt("opacityStep"):-opt("opacityStep")),opt("minimumOpacity"),100);
  alpha=opacityByte(pct);syncControls();
  SetLayeredWindowAttributes(win,0,BYTE(alpha),LWA_ALPHA);
 }else if(op.starts_with("scroll"))scroll(op=="scrollUp"?-180:180,L"Global");
 else if(trusted()&&!processing){
  if(op=="localWhisper"&&!local){
   if(message==L"Listening"||message==L"Preparing")return;
   if(!fs::exists(root/L"model.bin")||!record()){status(L"Whisper unavailable");return;}
   started=GetTickCount64();status(L"Listening (local)");local=true;
  }else if((op=="askAI"||op=="localWhisper")&&local){
   local=false;status(L"Transcribing");processing=true;pending=text;pendingRequest=requestId;
   transcribe(root/L"model.bin",[stamp=epoch.load()](auto a,int b,auto c){enqueue(stamp,a,b,std::move(c));});
  }else if(!local&&(op=="listen"||op=="askAI"))run(op,text,requestId);
 }
}
#include "touchpad.h"
TouchReports padReports;
ULONGLONG padSeen=0;
bool padRegistered=false;
int rawDelta=0;
ULONGLONG rawDue=0;
unsigned rawEpoch=0;
bool wheelArmed=false,rawAvailable=false;
void rawWheel(HRAWINPUT handle){
 if(!wheelGate.load()||held()!=wheelMods)return;
 RAWINPUTHEADER header{};UINT size=sizeof(header);
 if(GetRawInputData(handle,RID_HEADER,&header,&size,sizeof(header))==UINT(-1))return;
 if(header.dwType==RIM_TYPEHID){
  if(header.dwSize<sizeof(RAWINPUTHEADER)+8||header.dwSize>65536)return;
  if(header.hDevice!=padReports.device&&!padReports.open(header.hDevice))return;
  static std::vector<BYTE> buffer;
  size=header.dwSize;buffer.resize(size);
  if(GetRawInputData(handle,RID_INPUT,buffer.data(),&size,sizeof(header))!=header.dwSize)return;
  auto& hid=reinterpret_cast<RAWINPUT*>(buffer.data())->data.hid;
  if(!hid.dwSizeHid||hid.dwCount>(size-sizeof(header)-8)/hid.dwSizeHid)return;
  auto now=GetTickCount64();
  int distance=0;
  for(DWORD i=0;i<hid.dwCount;++i)
   distance+=padReports.packet(reinterpret_cast<char*>(hid.bRawData+i*hid.dwSizeHid),hid.dwSizeHid,now);
  if(distance){
   if(now-hookAt.load()>130){
    padSeen=now;
    rawDelta=0;
    int pixels=distance*opt("scrollPercent")/100;
    scroll(settings["reverseScroll"].get<bool>()?-pixels:pixels,L"Touchpad");
   }
  }
  return;
 }
 RAWINPUT input{};UINT bytes=sizeof(input);
 if(GetRawInputData(handle,RID_INPUT,&input,&bytes,sizeof(RAWINPUTHEADER))==UINT(-1)||input.header.dwType!=RIM_TYPEMOUSE)return;
 const auto& mouse=input.data.mouse;
 if(!(mouse.usButtonFlags&(RI_MOUSE_WHEEL|RI_MOUSE_HWHEEL)))return;
 auto now=GetTickCount64();
 if(now-hookAt.load()<100||now-padSeen<130)return;
 if(!rawDelta){rawDue=now+45;rawEpoch=epoch.load();}
 int n=short(mouse.usButtonData);
 rawDelta=std::clamp(rawDelta+((mouse.usButtonFlags&RI_MOUSE_WHEEL)?-n:n),-1400,1400);
}
void tick(){
 bool armedSarvam=(phoneSarvam||settings["whisperBackend"]=="Sarvam")&&IsWindowVisible(win)&&trusted()&&!toolsPage&&
    !local&&!processing&&message!=L"Listening"&&message!=L"Starting mic"&&sarvam::keyConfigured;
 bool wasBuffering=sarvam::buffering();
 if(sarvamSession||armedSarvam){
  static ULONGLONG nextMicAttempt=0;
  auto now=GetTickCount64();
  if(!sarvam::buffering()&&now>=nextMicAttempt){sarvam::startMic();nextMicAttempt=now+3000;}
  sarvam::lookback=opt("sarvamLookback");
  if(sarvamSession&&now-started>=1000ULL*opt("sarvamLimit")&&!sarvam::ending.exchange(true)){
   sarvam::cv.notify_one();status(L"Finalizing Sarvam");
  }
 }else if(sarvam::buffering())sarvam::stopMic();
 if(wasBuffering!=(sarvam::buffering()))repaint();
 if(rawDelta&&GetTickCount64()>=rawDue){
  if(GetTickCount64()-hookAt.load()>=100&&wheelGate.load()&&rawEpoch==epoch)
   PostMessage(win,WM_APP+2,rawEpoch,rawDelta);
  rawDelta=0;
 }
 wheelGate.store(ready&&!toolsPage&&!asking&&!exitAt&&IsWindowVisible(win)?wheelMods:0);
 bool armed=wheelGate.load()&&held()==wheelMods;
 if(armed!=wheelArmed){if(!armed)padReports.reset();wheelArmed=armed;repaint();}
 if(scrollBusy&&GetTickCount64()-scrollStarted>2000){++scrollTicket;scrollBusy=false;}
 if(!padRegistered&&!wheelAvailable&&!rawAvailable&&wheelMods&&notice.empty()){notice="Wheel unavailable";repaint();}
 if(wheelAvailable&&notice=="Wheel unavailable"){notice.clear();repaint();}
 if(typing&&(GetForegroundWindow()!=typingOwner||!IsWindowVisible(win)||GetTickCount64()-lastEdit>1000ULL*opt("typingTimeout")))endTyping();
 std::deque<Command> batch;
 {std::lock_guard lock(guard);queue.swap(batch);}
 if(exitAt&&std::any_of(batch.begin(),batch.end(),[](const Command& c){return c.op=="cancelExit";})){
  exitAt=0;phoneExit(0);repaint();
 }
 auto now=GetTickCount64();
 if(guardOff.expire(now))syncControls();
 if(exitAt){
  if(now>=exitAt){exitAt=0;DestroyWindow(win);return;}
  int left=int((exitAt-now+999)/1000);
  if(left!=secondsLeft){secondsLeft=left;phoneExit(left);repaint();}
 }
 if(scrollUntil&&GetTickCount64()>scrollUntil){scrollUntil=0;repaint();}
 for(auto& c:batch){
  if(c.op.starts_with("sarvam")){
   if(!sarvamSession||c.stamp!=epoch||unsigned(c.amount)!=sarvamJob)continue;
   if(c.op=="sarvamDraft"){run("draft",c.text);continue;}
   sarvamSession=false;
   if(c.op=="sarvamDone"){
    if(sarvamSend)run("askAI",sarvamText,sarvamRequest);
    else run("draftCommit");
    status(L"Sarvam draft ready");
   }else status(L"Sarvam connection failed");
   sarvamSend=false;sarvamText.clear();
  }else if(c.op=="result"){
   processing=false;
   if(c.stamp==epoch&&trusted()){
    if(c.text.empty())status(L"No transcription");
    else run("askAI",c.text+(pending.empty()?"":" "+pending),pendingRequest);
   }
   pending.clear();
  }else if(c.stamp==epoch){
   if(c.op=="phone")scroll(c.amount,L"Phone");
   else action(c.op,c.text,c.amount);
  }
 }
 if(delta&&!scrollBusy&&trusted()){int step=delta;delta=0;run("scroll",std::to_string(step));}
 if(local&&GetTickCount64()-started>=120000){cancelRecording();local=false;status(L"Recording timed out");}
 POINT p;GetCursorPos(&p);
 auto h=WindowFromPoint(p);
 if(h==win||IsChild(win,h))SetCursor(LoadCursor(nullptr,IDC_ARROW));
}
RECT choiceRect(RECT r,int i){
 LONG x=r.right/2,y=r.bottom/2+(-92+(i-1)*65);
 return {x-142,y,x+142,y+54};
}
void paint(){
 PAINTSTRUCT ps;HDC dc=BeginPaint(win,&ps);
 RECT r;GetClientRect(win,&r);
 auto fill=[&](RECT area,COLORREF c){auto b=CreateSolidBrush(c);FillRect(dc,&area,b);DeleteObject(b);};
 fill(r,RGB(17,24,39));SetBkMode(dc,TRANSPARENT);
 auto font=CreateFont(-16,0,0,0,FW_MEDIUM,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
 auto old=SelectObject(dc,font);
 auto label=[&](RECT area,std::wstring s,COLORREF c=RGB(220,230,248)){
  SetTextColor(dc,c);DrawText(dc,s.c_str(),-1,&area,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
 };
 LONG w=r.right;
 if(typing){
  fill({5,4,w-5,42},RGB(16,112,85));
  label({6,4,w-66,42},wheelArmed&&scrollUntil?L"Typing ON  |  Scrolling":L"Typing ON");
  label({w-64,4,w-6,42},L"Done");
 }else if(asking){
  label({5,4,w-150,42},L"Do you want to go to Services?");
  RECT yes{w-146,6,w-80,40},no{w-74,6,w-8,40};
  fill(yes,RGB(26,104,94));fill(no,RGB(54,69,96));
  label(yes,L"Yes");label(no,L"No");
 }else if(exitAt){
  fill({4,4,w-4,42},RGB(139,48,54));
  label({4,4,w-4,42},L"Closing in "+std::to_wstring(secondsLeft)+L"s   |   Click here to cancel");
 }else{
 label({10,4,108,42},service?L"\u2039  Services":L"Overlay",RGB(111,232,205));
 label({110,4,w<620?w-210:w-342,42},!notice.empty()&&!toolsPage?wide(notice):through?(guardOff.count?L"Off: "+std::to_wstring(guardOff.count)+L"/"+std::to_wstring(opt("offTaps")):L"Click-through"):message,message.starts_with(L"Listening")?RGB(89,250,189):RGB(220,230,248));
 if(w>=620)label({w-340,4,w-211,42},L"Scroll: "+source,scrollUntil?RGB(89,250,189):RGB(220,230,248));
 label({w-210,2,w-100,22},wheelArmed?(scrollUntil&&source==L"Touchpad"?L"Touchpad":scrollUntil&&source==L"Keyboard"?L"Scrolling":L"Scroll ready"):sarvamSession?L"Sarvam live":sarvam::buffering()?L"Mic buffer ON":remote?L"Remote ON":L"Remote OFF",remote?RGB(91,246,195):RGB(176,188,208));
 label({w-210,22,w-100,44},url.empty()?L"Retry phone":L"Copy phone");
 label({w-100,4,w-53,42},service?L"\u21bb":L"");
 label({w-53,4,w-6,42},L"\u00d7");
 }
 if(service&&!toolsPage){
  fill({4,45,w-4,72},RGB(28,39,57));
  label({5,45,w/2,72},sarvamSession?L"Sarvam live":sarvam::buffering()?L"Mic buffer ON":message);
  label({w/2,45,w-5,72},L"Scroll: "+source);
 }
 if(toolsPage)drawPanel(r,fill,label);
 else if(!service)for(int i:{1,2,3}){
  auto box=choiceRect(r,i);
  fill(box,i==1?RGB(29,107,99):RGB(52,79,150));
  label(box,i==1?L"Open ChatGPT":i==2?L"Open Gemini":L"Tools");
 }
 if(!excluded)fill({0,r.bottom-4,w,r.bottom},RGB(255,155,105));
 SelectObject(dc,old);DeleteObject(font);EndPaint(win,&ps);
}
void connectPhone(){
 if(!url.empty())return;
 url=wide(startPhone(root,load("phone.html"),[](auto op,int n,auto s){enqueue(epoch.load(),op,n,std::move(s));}));
 if(url.empty())SetTimer(win,3,4000,nullptr);
 else KillTimer(win,3);
 repaint();
}
void copyPhone(){
 if(url.empty())connectPhone();
 if(url.empty()||!OpenClipboard(win))return;
 auto size=(url.size()+1)*sizeof(wchar_t);
 auto mem=GlobalAlloc(GMEM_MOVEABLE,size);
 if(auto data=GlobalLock(mem)){
  memcpy(data,url.c_str(),size);GlobalUnlock(mem);EmptyClipboard();
  if(SetClipboardData(CF_UNICODETEXT,mem)){mem=nullptr;status(L"Link copied");}
 }
 if(mem)GlobalFree(mem);
 CloseClipboard();
}
POINT anchor{};RECT initial{};int drag=0;
void click(POINT p){
 RECT r;GetClientRect(win,&r);
 if(typing&&p.y<46){endTyping();return;}
 if(toolsPage&&p.y>=46){panelClick(p,r);return;}
 if(asking&&p.y<46){
  asking=false;repaint();
  if(p.x>=r.right-146&&p.x<r.right-80&&p.y>=6&&p.y<40)openView(0);
  return;
 }
 if(exitAt&&p.y<46){exitAt=0;phoneExit(0);repaint();return;}
 drag=corner(r,p);
 if(!drag&&p.y<46){
  if(p.x>=r.right-53){PostMessage(win,WM_CLOSE,0,0);return;}
  if(p.x>=r.right-100){if(service&&!toolsPage)openView(service);return;}
  if(p.x>=r.right-210){if(p.y<22)action("keyboardRemote");else copyPhone();return;}
  if(p.x<108&&service&&!toolsPage){asking=true;repaint();return;}
  drag=HTCAPTION;
 }
 if(drag){GetCursorPos(&anchor);GetWindowRect(win,&initial);SetCapture(win);return;}
 if(!service)for(int i:{1,2,3}){auto box=choiceRect(r,i);if(PtInRect(&box,p)){if(i==3)panel(true);else openView(i);return;}}
}
void resizeDrag(){
 POINT p;GetCursorPos(&p);
 RECT r=initial,area=workArea(win);
 int x=p.x-anchor.x,y=p.y-anchor.y;
 if(drag==HTCAPTION)OffsetRect(&r,x,y);
 else{
  LONG mw=std::min(minWidth,area.right-area.left),mh=std::min(340L,area.bottom-area.top);
  if(drag==HTTOPLEFT||drag==HTBOTTOMLEFT)r.left=std::clamp(r.left+x,area.left,r.right-mw);
  else r.right=std::clamp(r.right+x,r.left+mw,area.right);
  if(drag==HTTOPLEFT||drag==HTTOPRIGHT)r.top=std::clamp(r.top+y,area.top,r.bottom-mh);
  else r.bottom=std::clamp(r.bottom+y,r.top+mh,area.bottom);
 }
 moveTo(r);
}
LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_INPUT:rawWheel(reinterpret_cast<HRAWINPUT>(l));break;
 case WM_APP+2:if(GetTickCount64()-padSeen>130&&w==epoch&&wheelMods&&!toolsPage&&!asking&&!exitAt&&IsWindowVisible(win)){
  static int fraction=0;
  int scaled=int(l)*opt("scrollPercent")+fraction;
  fraction=scaled%100;
  scroll(scaled/100*(settings["reverseScroll"].get<bool>()?-1:1),L"Keyboard");
 }return 0;
 case WM_KEYDOWN:case WM_SYSKEYDOWN:if(!captureKey.empty()){captureBinding(UINT(w));return 0;}break;
 case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE&&!captureKey.empty()){captureKey.clear();refreshKeys();}break;
 case WM_APP+3:if(w==epoch)pressMic(LOWORD(l),HIWORD(l));return 0;
 case WM_APP+1:if(w==instance)openView(service);return 0;
 case WM_SETCURSOR:SetCursor(LoadCursor(nullptr,IDC_ARROW));return TRUE;
 case WM_SYSCOMMAND:if((w&0xfff0)==SC_MAXIMIZE||(w&0xfff0)==SC_SIZE||(w&0xfff0)==SC_MOVE)return 0;break;
 case WM_LBUTTONDOWN:click({GET_X_LPARAM(l),GET_Y_LPARAM(l)});return 0;
 case WM_MOUSEMOVE:if(drag)resizeDrag();return 0;
 case WM_LBUTTONUP:if(drag)ReleaseCapture();return 0;
 case WM_CAPTURECHANGED:drag=0;return 0;
 case WM_SIZE:if(win){page=0;layout();repaint();}return 0;
 case WM_DISPLAYCHANGE:case WM_SETTINGCHANGE:if(win){RECT r;GetWindowRect(h,&r);moveTo(r);}return 0;
 case WM_MOUSEWHEEL:scroll(-GET_WHEEL_DELTA_WPARAM(w),L"Inside");return 0;
 case WM_HOTKEY:if(w>=textId){applyTextKey(int(w));return 0;}if(shortcuts.contains(int(w))){auto a=shortcuts[int(w)];if(!toolsPage||a=="tools"||a=="keyboardRemote"||a=="emergencyHide"||a=="cancelExit")action(a);}return 0;
 case WM_TIMER:if(w==3)connectPhone();else if(w==1)tick();else if(!local&&!processing&&IsWindowVisible(h))run("status");return 0;
 case WM_PAINT:if(win){paint();return 0;}break;
 case WM_CLOSE:
  endTyping();
  asking=false;
  if(exitAt){exitAt=0;phoneExit(0);repaint();return 0;}
  if(through||!IsWindowVisible(h))return 0;
  secondsLeft=opt("exitSeconds");phoneExit(secondsLeft);exitAt=GetTickCount64()+secondsLeft*1000;repaint();return 0;
 case WM_DESTROY:sarvam::captureWorker.request_stop();if(sarvam::captureWorker.joinable())sarvam::captureWorker.join();cancelSarvam(true);releaseTextKeys();stopWheel();closeView();unbind(h);stopPhone();PostQuitMessage(0);return 0;
 }
 return DefWindowProc(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE app,HINSTANCE,PWSTR,int){
 auto singleton=CreateMutex(nullptr,FALSE,L"Local\\NativeOverlaySingle");
 if(!singleton||GetLastError()==ERROR_ALREADY_EXISTS)return 1;
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 1;
 try{
  wchar_t exe[32768],folder[32768];
  GetModuleFileName(nullptr,exe,32768);
  if(!GetEnvironmentVariable(L"LOCALAPPDATA",folder,32768))throw std::runtime_error("folder");
  root=fs::path(folder)/L"NativeOverlay";fs::create_directories(root);
  base=fs::path(exe).parent_path();
  chat=wide(load("chatgpt.js"));gemi=wide(load("gemini.js"));bridge=wide(load("bridge.js"));
  WNDCLASS wc{};wc.lpfnWndProc=proc;wc.hInstance=app;wc.lpszClassName=L"NativeOverlay";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
  RegisterClass(&wc);
  auto a=workArea(nullptr);
  win=CreateWindowEx(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_LAYERED,wc.lpszClassName,L"Native Overlay",WS_POPUP|WS_CLIPCHILDREN,
   std::max(a.left,(a.left+a.right-900)/2),std::max(a.top,(a.top+a.bottom-650)/2),std::min(900L,a.right-a.left),std::min(650L,a.bottom-a.top),nullptr,nullptr,app,nullptr);
  if(!win)throw std::runtime_error("window");
  SetLayeredWindowAttributes(win,0,255,LWA_ALPHA);
  excluded=SetWindowDisplayAffinity(win,WDA_EXCLUDEFROMCAPTURE);
  defaults=Config::parse(load("defaults.json"));keys=defaults;keys.update(Config::parse(load("shortcuts.json")));
  settings=Config::parse(load("settings-defaults.json"));settings.update(Config::parse(load("settings.json")));
  sarvam::keyConfigured=!sarvam::key().empty();
  refreshKeys();
  RAWINPUTDEVICE device{1,2,RIDEV_INPUTSINK,win};
  rawAvailable=RegisterRawInputDevices(&device,1,sizeof(device))!=FALSE;
  RAWINPUTDEVICE touch{13,5,RIDEV_INPUTSINK,win};
  padRegistered=RegisterRawInputDevices(&touch,1,sizeof(touch))!=FALSE;
  sarvam::startPolling();
  startWheel();
  connectPhone();
  SetTimer(win,1,20,nullptr);SetTimer(win,2,500,nullptr);show(true);
  MSG msg;
  while(GetMessage(&msg,nullptr,0,0)>0){
   if((msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN)&&captureKey.empty()&&!focusedKeys.empty()){
    auto it=focusedKeys.find({held(),UINT(msg.wParam)});
    if(it!=focusedKeys.end()){
     auto a=it->second;
     if(!(msg.lParam&(1LL<<30))||a.starts_with("move")||a.starts_with("width")||a.starts_with("height")||a.starts_with("scroll"))action(a);
     continue;
    }
   }
   if(msg.message==WM_MOUSEWHEEL&&IsChild(win,msg.hwnd)&&source!=L"Inside"){source=L"Inside";repaint();}
   TranslateMessage(&msg);DispatchMessage(&msg);
  }
 }catch(...){
  stopPhone();MessageBox(nullptr,L"Check application files, profile folder and shortcuts.json.",L"Startup failed",MB_ICONERROR);
  return 1;
 }
 CoUninitialize();CloseHandle(singleton);return 0;
}



