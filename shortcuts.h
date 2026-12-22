#pragma once
#include <map>
#include <sstream>
#include <set>
#include <nlohmann/json.hpp>
using Config=nlohmann::ordered_json;
inline Config keys,defaults,working,settings,options;
inline std::map<int,std::string> shortcuts;
inline bool remote=false,typing=false,toolsPage=false;
inline std::map<std::pair<UINT,UINT>,std::string> focusedKeys;
inline std::string bindingWarning;
inline UINT wheelMods=0;
inline std::map<UINT,std::string> names={{VK_LEFT,"Left"},{VK_RIGHT,"Right"},{VK_UP,"Up"},{VK_DOWN,"Down"},{VK_PRIOR,"PageUp"},{VK_NEXT,"PageDown"},{VK_SPACE,"Space"},{VK_ESCAPE,"Esc"},{VK_RETURN,"Enter"},{VK_OEM_PERIOD,"."},{VK_OEM_PLUS,"Plus"},{VK_OEM_MINUS,"Minus"},{VK_HOME,"Home"},{VK_END,"End"},{VK_INSERT,"Insert"},{VK_DELETE,"Delete"},{VK_TAB,"Tab"},{VK_BACK,"Backspace"},{VK_OEM_COMMA,","},{VK_OEM_2,"Slash"}};
inline std::string keyName(UINT v){
 if((v>='A'&&v<='Z')||(v>='0'&&v<='9'))return std::string(1,char(v));
 if(v>=VK_F1&&v<=VK_F24)return "F"+std::to_string(v-VK_F1+1);
 if(v>=VK_NUMPAD0&&v<=VK_NUMPAD9)return "Num"+std::to_string(v-VK_NUMPAD0);
 return names.contains(v)?names.at(v):"";
}
inline std::string combo(UINT mods,UINT vk){
 std::string s;
 if(mods&MOD_CONTROL)s+="Ctrl+";
 if(mods&MOD_ALT)s+="Alt+";
 if(mods&MOD_SHIFT)s+="Shift+";
 if(mods&MOD_WIN)s+="Win+";
 if(vk)s+=keyName(vk);else if(!s.empty())s.pop_back();
 return s;
}
inline UINT held(){
 auto down=[](int v){return GetAsyncKeyState(v)&0x8000;};
 return (down(VK_SHIFT)?MOD_SHIFT:0)|(down(VK_CONTROL)?MOD_CONTROL:0)|(down(VK_MENU)?MOD_ALT:0)|((down(VK_LWIN)||down(VK_RWIN))?MOD_WIN:0);
}
inline std::string lower(std::string s){
 for(char& c:s)c=char(tolower((unsigned char)c));return s;
}
inline std::pair<UINT,UINT> parseKey(std::string s){
 std::erase(s,' ');std::istringstream in(lower(s));std::string p;UINT m=0,v=0;
 while(std::getline(in,p,'+')){
  if(p=="shift")m|=MOD_SHIFT;
  else if(p=="ctrl")m|=MOD_CONTROL;
  else if(p=="alt")m|=MOD_ALT;
  else if(p=="win")m|=MOD_WIN;
  else{
   if(v||p.empty())throw std::runtime_error("Invalid binding");
   for(UINT i=1;i<255;++i)if(lower(keyName(i))==p){v=i;break;}
   if(!v)throw std::runtime_error("Unknown key");
  }
 }
 return {m,v};
}
inline void unbind(HWND h){
 for(auto& [id,a]:shortcuts)UnregisterHotKey(h,id);
 shortcuts.clear();focusedKeys.clear();wheelMods=0;bindingWarning.clear();
}
inline std::string bindKeys(HWND h,const Config& cfg,bool test=false){
 unbind(h);int id=0;std::string error;
 std::set<std::pair<UINT,UINT>> used;
 for(auto& [a,val]:cfg.items()){
  bool always=a=="keyboardRemote"||a=="tools"||a=="emergencyHide"||a=="cancelExit"||a=="localWhisper";
  bool active=always||(typing?(a=="askAI"||a=="exitTyping"):(remote&&a!="exitTyping"));
  std::istringstream parts(val.get<std::string>());std::string key;
  while(std::getline(parts,key,';')){
   if(key.empty())continue;
   auto [m,v]=parseKey(key);
   if(a=="scrollModifier"){if(v||!m)return "Modifier only";if(remote)wheelMods=m;continue;}
   if(!v||(!m&&v<VK_F1))return "Use a modifier";
   if(!used.emplace(m,v).second)return "Duplicate "+key;
   if(!test&&!active)continue;
   bool repeat=a.starts_with("move")||a.starts_with("width")||a.starts_with("height")||a.starts_with("opacity")||a.starts_with("scroll");
   if(RegisterHotKey(h,++id,m|(repeat?0:MOD_NOREPEAT),v))shortcuts[id]=a;
   else if(GetLastError()==ERROR_ACCESS_DENIED){
    focusedKeys[{m,v}]=a;bindingWarning="Focused keys only";
   }else error="Unavailable "+key;
  }
 }
 return error;
}
inline int opt(const char* name){return settings.at(name).get<int>();}

