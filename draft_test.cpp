#include "draft_buffer.h"
#include <cassert>
int main(){
 DraftBuffer b;
 b.append(L"H");b.append(L"ello");b.backspace();
 assert(b.value==L"Hell");
 b.append(L"o\r\nWorld");assert(b.value==L"Hello\nWorld");
 b.append(L"\U0001F600");b.backspace();assert(b.value==L"Hello\nWorld");
 b.clear();b.backspace();b.append(L"Next");assert(b.value==L"Next");
 b.clear();b.append(std::wstring(4100,L'a'));assert(b.value.size()==4096);
 b.clear();assert(b.value.empty());
}