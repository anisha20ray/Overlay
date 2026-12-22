#pragma once
#include <string>
struct DraftBuffer {
 std::wstring value;
 void clear(){value.clear();}
 void append(std::wstring_view s){
  for(size_t i=0;i<s.size()&&value.size()<4096;++i){
   wchar_t c=s[i];
   if(c==L'\r'){if(i+1<s.size()&&s[i+1]==L'\n')++i;c=L'\n';}
   if(c>=0xd800&&c<=0xdbff){
    if(value.size()>4094||i+1>=s.size()||s[i+1]<0xdc00||s[i+1]>0xdfff)break;
    value+=c;value+=s[++i];
   }else if(c<0xdc00||c>0xdfff)value+=c;
  }
 }
 void backspace(){
  if(value.empty())return;
  auto c=value.back();value.pop_back();
  if(c>=0xdc00&&c<=0xdfff&&!value.empty())value.pop_back();
 }
};
