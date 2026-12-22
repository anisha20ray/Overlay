#pragma once
int page=0;
std::string captureKey,notice;
bool alternate=false,settingsPage=false;
#include "draft_buffer.h"
DraftBuffer laptop;
HWND typingOwner{};
std::map<int,std::pair<UINT,UINT>> textBindings;
constexpr int textId=8000;
void releaseTextKeys(){
 for(auto& [id,pair]:textBindings)UnregisterHotKey(win,id);
 textBindings.clear();
}
bool textKey(UINT mods,UINT v){
 int id=textId+int(textBindings.size());
 if(!RegisterHotKey(win,id,mods,v))return false;
 textBindings[id]={mods,v};return true;
}
bool reserveTextKeys(){
 for(UINT v=0;v<256;v++){
  bool printable=(v>='A'&&v<='Z')||(v>='0'&&v<='9')||
   (v>=VK_OEM_1&&v<=VK_OEM_3)||(v>=VK_OEM_4&&v<=VK_OEM_7)||v==VK_SPACE||v==VK_ADD;
  if(printable&&(!textKey(0,v)||!textKey(MOD_SHIFT,v)))return false;
 }
 return textKey(0,VK_RETURN)&&textKey(0,VK_BACK)&&textKey(MOD_SHIFT,VK_BACK)&&textKey(MOD_CONTROL|MOD_NOREPEAT,'V');
}
ULONGLONG lastEdit=0;
#include "wheel.h"
void phoneMode(int,int,int,int);
void refreshKeys(){
 notice=bindKeys(win,keys);if(notice.empty())notice=bindingWarning;
 phoneMode(typing?2:remote?1:0,opt("holdDelay"),opt("repeatInterval"),opt("offTaps"));
 repaint();
}
void endTyping(bool erase=false){
 if(typing){releaseTextKeys();typing=false;typingOwner=nullptr;refreshKeys();}
 if(erase)laptop.clear();
}
void startTyping(){
 if(!trusted()||toolsPage||exitAt||asking||local||processing||message==L"Listening"||message==L"Preparing"){
  notice="Check chat first";repaint();return;
 }
 show(true);typingOwner=GetForegroundWindow();typing=true;lastEdit=GetTickCount64();
 refreshKeys();
 if(!typingOwner||!notice.empty()||!reserveTextKeys()){
  endTyping();notice="Typing unavailable";repaint();return;
 }
 UpdateWindow(win);
}
void applyTextKey(int id){
 if(!typing||!textBindings.contains(id))return;
 if(!IsWindowVisible(win)||GetForegroundWindow()!=typingOwner||!trusted()){endTyping();return;}
 auto [mods,v]=textBindings.at(id);
 lastEdit=GetTickCount64();
 if(v==VK_ADD||(v==VK_OEM_PLUS&&(mods&MOD_SHIFT)))laptop.append(L"+");
 else if(v==VK_BACK)laptop.backspace();
 else if(v==VK_RETURN)laptop.append(L"\n");
 else if(mods&MOD_CONTROL){
  if(!OpenClipboard(win))return;
  HANDLE data=GetClipboardData(CF_UNICODETEXT);
  if(data){
   auto p=static_cast<const wchar_t*>(GlobalLock(data));
   if(p){laptop.append({p,wcsnlen_s(p,GlobalSize(data)/sizeof(wchar_t))});GlobalUnlock(data);}
  }
  CloseClipboard();
 }else{
  BYTE state[256]{};
  state[VK_SHIFT]=(mods&MOD_SHIFT)?128:0;state[VK_CAPITAL]=GetKeyState(VK_CAPITAL)&1;
  HKL layout=GetKeyboardLayout(GetWindowThreadProcessId(typingOwner,nullptr));
  wchar_t out[8]{};
  int length=ToUnicodeEx(v,MapVirtualKeyEx(v,MAPVK_VK_TO_VSC,layout),state,out,8,4,layout);
  if(length<=0)return;
  laptop.append({out,size_t(length)});
 }
 int n=int(laptop.value.size());
 std::string draft(n*4,0);
 if(n)draft.resize(WideCharToMultiByte(CP_UTF8,0,laptop.value.data(),n,draft.data(),int(draft.size()),nullptr,nullptr));
 run("draft",draft);repaint();
}
void panel(bool on){
 endTyping();toolsPage=on;asking=false;captureKey.clear();page=0;settingsPage=false;
 if(controller)controller->put_IsVisible(!on&&IsWindowVisible(win));
 if(on){
  working=keys;options=settings;notice=bindingWarning.empty()?"Choose a key or add an alternative":bindingWarning;
  show(true);if(controller)controller->put_IsVisible(FALSE);
  SetForegroundWindow(win);SetFocus(win);
 }else refreshKeys();
 repaint();
}
int rows(){RECT r;GetClientRect(win,&r);return std::max(1L,(r.bottom-160)/37);}
Config& entries(){return settingsPage?options:working;}
std::string rowName(int i){
 auto it=entries().begin();std::advance(it,i);return it.key();
}
std::wstring pretty(std::string key){
 std::wstring out;
 for(unsigned char c:key){if(isupper(c)&&!out.empty())out+=L' ';out+=wchar_t(c);}
 out[0]=towupper(out[0]);return out;
}
template<class F,class L>void drawPanel(RECT r,F fill,L label){
 LONG w=r.right,b=r.bottom;
 auto button=[&](RECT rect,std::wstring text,bool accent=false){
  fill(rect,accent?RGB(20,102,91):RGB(38,53,78));label(rect,text,RGB(230,243,250));
 };
 button({12,50,102,84},L"Back");
 button({108,50,219,84},L"Shortcuts",!settingsPage);
 button({225,50,329,84},L"Settings",settingsPage);
 button({w-99,50,w-12,84},L"Save",true);
 int count=int(entries().size());
 for(int i=0;i<rows()&&page+i<count;i++){
  LONG y=92+i*37;
  auto a=rowName(page+i);
  label({8,y,172,y+32},pretty(a),RGB(207,218,236));
  if(settingsPage){
   auto& v=options[a];
   button({174,y,230,y+32},L"-");
   label({232,y,w-76,y+32},a=="sarvamKey"?(!sarvam::keyConfigured?L"Set API key":L"Update API key"):wide(v.is_string()?v.get<std::string>():v.dump()),RGB(109,241,211));
   button({w-72,y,w-12,y+32},L"+");
  }else{
   auto k=working[a].get<std::string>();
   std::replace(k.begin(),k.end(),';','/');
   button({174,y,w-112,y+32},captureKey==a?L"Press keys":k.empty()?L"Disabled":wide(k),captureKey==a);
   button({w-107,y,w-69,y+32},L"+");
   button({w-64,y,w-12,y+32},L"Off");
  }
 }
 label({8,b-68,w-8,b-43},wide(notice),RGB(255,207,129));
 button({12,b-41,100,b-9},L"Previous");
 label({101,b-41,w-216,b-9},std::to_wstring(page+1)+L"-"+std::to_wstring(std::min(count,page+rows()))+L" / "+std::to_wstring(count),RGB(215,224,240));
 button({w-212,b-41,w-130,b-9},L"Next");
 button({w-124,b-41,w-12,b-9},L"Defaults");
}
void storeConfig(const char* filename,const Config& data){
 auto file=base/filename,tmp=file;tmp+=L".tmp";
 std::ofstream out(tmp);out<<data.dump(2)<<'\n';out.close();
 if(!out||!MoveFileEx(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING))throw std::runtime_error("Cannot save configuration");
}
void savePanel(){
 try{
  if(working["keyboardRemote"]==""||working["exitTyping"]=="")throw std::runtime_error("Keep remote and exit typing bound");
  auto err=bindKeys(win,working,true);
  if(!err.empty())throw std::runtime_error(err);
  storeConfig("shortcuts.json",working);storeConfig("settings.json",options);
  keys=working;settings=options;refreshKeys();notice=bindingWarning.empty()?"Saved":"Saved - focused keys only";
 }catch(const std::exception& e){refreshKeys();notice=e.what();}
}
void captureBinding(UINT vk){
 UINT m=held();bool modifier=vk==VK_CONTROL||vk==VK_MENU||vk==VK_SHIFT||vk==VK_LWIN||vk==VK_RWIN;
 if(captureKey=="scrollModifier"){
  if(!modifier||!m)return;
  vk=0;
 }else if(modifier||keyName(vk).empty())return;
 std::string k=combo(m,vk),old=working[captureKey];
 working[captureKey]=(alternate&&!old.empty()?old+";":"")+k;
 captureKey.clear();refreshKeys();notice="Press Save to apply";repaint();
}
void panelClick(POINT p,RECT r){
 LONG x=p.x,y=p.y,w=r.right,b=r.bottom;
 if(!captureKey.empty()){captureKey.clear();refreshKeys();}
 if(y<86){
  if(x<105){panel(false);return;}
  if(x>=w-99)savePanel();
  else{settingsPage=x>=222;page=0;}
 }else if(y>=b-42){
  if(x<105)page=std::max(0,page-rows());
  else if(x>=w-124){working=defaults;options=Config::parse(load("settings-defaults.json"));notice="Defaults restored. Save to apply";}
  else if(x>=w-212&&page+rows()<int(entries().size()))page+=rows();
 }else if(y>=92&&y<92+37*rows()&&x>=174){
  int i=page+(y-92)/37;
  if(i>=int(entries().size()))return;
  auto a=rowName(i);
  if(settingsPage){
   auto& v=options[a];
   if(a=="sarvamKey"){notice=sarvam::editKey(win)?"Sarvam key saved to Windows":"Sarvam key unchanged";}
   else if(v.is_string()){
    const std::vector<std::string> choices=a=="whisperBackend"?std::vector<std::string>{"Local","Sarvam"}:a=="sarvamModel"?std::vector<std::string>{"saaras:v4","saaras:v3-realtime"}:a=="sarvamLanguage"?std::vector<std::string>{"en-IN","hi-IN","auto"}:std::vector<std::string>{"balanced","fast"};
    auto found=std::find(choices.begin(),choices.end(),v.get<std::string>());
    auto index=found==choices.end()?0:int(found-choices.begin());
    int count=int(choices.size());v=choices[(index+(x<232?-1:1)+count)%count];
   }else if(v.is_boolean())v=!v.get<bool>();
   else{
    int step=a=="holdDelay"?50:a=="scrollPercent"||a=="repeatInterval"?10:1;
    int low=a=="sarvamLookback"?0:a=="sarvamLimit"?10:a=="minimumOpacity"?22:a=="repeatInterval"?20:1;
    int high=a=="sarvamLookback"?15:a=="sarvamLimit"?300:a=="exitSeconds"||a=="tapSeconds"||a=="offTaps"?30:a=="minimumOpacity"?90:1000;
    v=std::clamp(v.get<int>()+(x<232?-step:step),low,high);
   }
  }else if(x>=w-66){working[a]="";notice="Disabled. Save to apply";}
  else{
   captureKey=a;alternate=x>=w-110&&a!="scrollModifier";unbind(win);SetFocus(win);
   notice=a=="scrollModifier"?"Press a modifier":"Press shortcut or click elsewhere to cancel";
  }
 }
 repaint();
}
