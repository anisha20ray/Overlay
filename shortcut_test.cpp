#define NOMINMAX
#include <windows.h>
#include <fstream>
#include <cassert>
#include <iostream>
#include "shortcuts.h"
#include "controls.h"
int main(){
 assert(parseKey("SHIFT + t")==parseKey("shift+T"));
 assert(parseKey("Ctrl + Alt + .").second==VK_OEM_PERIOD);
 std::ifstream("shortcuts.json")>>keys;
 std::set<std::pair<UINT,UINT>> seen;
 for(auto& [a,val]:keys.items()){
  auto parsed=parseKey(val.get<std::string>());
  assert(seen.insert(parsed).second);
  assert(parseKey(combo(parsed.first,parsed.second))==parsed);
 }
 auto h=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,nullptr,nullptr);
 assert(h);
 if(RegisterHotKey(h,551,MOD_CONTROL|MOD_ALT,VK_F8))UnregisterHotKey(h,551);else std::cerr<<"Windows error "<<GetLastError()<<"\n";
 auto has=[](std::string a){for(auto& [k,v]:focusedKeys)if(v==a)return true;for(auto& [id,name]:shortcuts)if(name==a)return true;return false;};
 auto attempt=[&](){auto err=bindKeys(h,keys);if(!err.empty())std::cerr<<err<<"\n";};
 attempt();assert(!has("typing")&&!wheelMods);
 remote=true;attempt();assert(wheelMods==MOD_SHIFT&&has("typing")&&has("listen"));
 std::cout<<"Remote bindings registered: "<<shortcuts.size()<<"\n";
 typing=true;attempt();assert(has("exitTyping")&&has("askAI")&&!has("listen")&&!has("typing")&&wheelMods==MOD_SHIFT);
 auto duplicate=keys;duplicate["shot"]="shift+t";
 assert(bindKeys(h,duplicate,true).starts_with("Duplicate"));
 unbind(h);DestroyWindow(h);
 std::cout<<"Shortcut tests passed\n";
}

