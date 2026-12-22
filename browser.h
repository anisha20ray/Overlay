#pragma once
#include <objbase.h>
#include <wrl.h>
#include <WebView2.h>
#include <atomic>
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;
ComPtr<ICoreWebView2Controller> controller;
ComPtr<ICoreWebView2> web;
std::atomic<unsigned> epoch{0};
unsigned instance=0;
UINT64 navigation=0;
int service=0;
ULONGLONG scrollStarted=0,scrollTicket=0;
bool ready=false,scrollBusy=false,pollBusy=false;
std::wstring bridge,chat,gemi;
const wchar_t* home(){return service==1?L"https://chatgpt.com/":L"https://gemini.google.com/";}
void resetPage();
void status(std::wstring);
void layout(){
 if(!controller)return;
 RECT r;GetClientRect(win,&r);
 r.left=9;r.top=46;r.right-=9;r.bottom-=10;
 controller->put_Bounds(r);
 controller->NotifyParentWindowPositionChanged();
}
bool trusted(){
 if(!ready||!web||!service)return false;
 LPWSTR raw=nullptr;
 if(FAILED(web->get_Source(&raw))||!raw)return false;
 bool ok=std::wstring_view(raw).starts_with(home());
 CoTaskMemFree(raw);return ok;
}
void pressMic(int x,int y){
 if(!trusted()||x<0||y<0||x>20000||y>20000)return;
 for(auto type:{"mousePressed","mouseReleased"}){
  nlohmann::json params={{"type",type},{"button","left"},{"clickCount",1},{"x",x},{"y",y}};
  auto cb=Callback<ICoreWebView2CallDevToolsProtocolMethodCompletedHandler>(
    [stamp=epoch.load()](HRESULT hr,LPCWSTR)->HRESULT{
     if(stamp==epoch&&FAILED(hr))status(L"Check mic");
     return S_OK;
    });
  if(FAILED(web->CallDevToolsProtocolMethod(L"Input.dispatchMouseEvent",wide(params.dump()).c_str(),cb.Get()))){
   status(L"Check mic");return;
  }
 }
 status(L"Starting mic");
}
void run(std::string action,std::string value="",int requestId=0){
 if(!trusted())return;
 bool scroll=action=="scroll",poll=action=="status";
 if((scroll&&scrollBusy)||(poll&&pollBusy))return;
 if(scroll){scrollBusy=true;scrollStarted=GetTickCount64();++scrollTicket;}
 if(poll)pollBusy=true;
 auto stamp=epoch.load();
 auto arg=nlohmann::json(value).dump(-1,' ',true,nlohmann::json::error_handler_t::replace);
 auto script=L"((op,value,requestId)=>{\n"+(service==1?chat:gemi)+L"\n"+bridge+L"\n})(\""+wide(action)+L"\","+(scroll?wide(value):wide(arg))+L","+std::to_wstring(requestId)+L")";
 auto cb=Callback<ICoreWebView2ExecuteScriptCompletedHandler>([stamp,scroll,poll,ticket=scrollTicket,listen=action=="listen"](HRESULT hr,LPCWSTR result)->HRESULT{
  if(stamp!=epoch||(scroll&&ticket!=scrollTicket))return S_OK;
  if(scroll)scrollBusy=false;
  if(poll)pollBusy=false;
  if(!scroll&&SUCCEEDED(hr)&&result){
   std::wstring msg=result;
   int x=0,y=0;
   if(listen&&swscanf_s(result,L"[%d,%d]",&x,&y)==2){
    if(x>=0&&y>=0&&x<=20000&&y<=20000)PostMessage(win,WM_APP+3,stamp,MAKELPARAM(x,y));
    return S_OK;
   }
   if(msg.size()>2&&msg.size()<50&&msg.front()==L'"')status(msg.substr(1,msg.size()-2));
  }
  return S_OK;
 });
 if(FAILED(web->ExecuteScript(script.c_str(),cb.Get()))){
  if(scroll)scrollBusy=false;
  if(poll)pollBusy=false;
 }
}
void closeView(){
 ++instance;resetPage();
 web.Reset();
 if(controller)controller->Close();
 controller.Reset();
}
void failView(){status(L"Load failed - retry");}
void attach(unsigned id){
 EventRegistrationToken token{};
 web->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
 [id](ICoreWebView2*,ICoreWebView2NavigationStartingEventArgs* args)->HRESULT{
  if(id!=instance)return S_OK;
  LPWSTR raw=nullptr;args->get_Uri(&raw);
  std::wstring u=raw?raw:L"";CoTaskMemFree(raw);
  if(!u.starts_with(home())&&!u.starts_with(L"https://accounts.google.com/")&&
     !(service==1&&(u.starts_with(L"https://auth.openai.com/")||u.starts_with(L"https://auth0.openai.com/")))){
   args->put_Cancel(TRUE);return S_OK;
  }
  args->get_NavigationId(&navigation);
  resetPage();status(L"Loading");return S_OK;
 }).Get(),&token);
 web->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>(
 [id](ICoreWebView2*,ICoreWebView2NavigationCompletedEventArgs* args)->HRESULT{
  if(id!=instance)return S_OK;
  UINT64 nav=0;args->get_NavigationId(&nav);
  if(nav!=navigation)return S_OK;
  BOOL success=FALSE;args->get_IsSuccess(&success);
  ready=success;
  status(!ready?L"Load failed":trusted()?L"Ready":L"Sign in");
  return S_OK;
 }).Get(),&token);
 web->add_ProcessFailed(Callback<ICoreWebView2ProcessFailedEventHandler>(
 [id](ICoreWebView2*,ICoreWebView2ProcessFailedEventArgs* args)->HRESULT{
  COREWEBVIEW2_PROCESS_FAILED_KIND kind{};
  args->get_ProcessFailedKind(&kind);
  if(id==instance&&(kind==COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED||kind==COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED)){
   resetPage();PostMessage(win,WM_APP+1,id,0);
  }
  return S_OK;
 }).Get(),&token);
 web->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>(
 [](ICoreWebView2*,ICoreWebView2NewWindowRequestedEventArgs* a)->HRESULT{return a->put_Handled(TRUE);}
 ).Get(),&token);
 ComPtr<ICoreWebView2Settings> settings;
 if(SUCCEEDED(web->get_Settings(&settings))){
  settings->put_AreDefaultContextMenusEnabled(FALSE);
  settings->put_AreDevToolsEnabled(FALSE);
  settings->put_IsStatusBarEnabled(FALSE);
 }
 layout();controller->put_IsVisible(!toolsPage&&IsWindowVisible(win));
 if(FAILED(web->Navigate(home())))failView();
}
void openView(int choice){
 closeView();service=choice;
 status(choice?L"Loading":L"Ready");InvalidateRect(win,nullptr,FALSE);
 if(!choice)return;
 auto id=instance;
 auto created=Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
 [id](HRESULT hr,ICoreWebView2Environment* env)->HRESULT{
  if(id!=instance)return S_OK;
  if(FAILED(hr)||!env){failView();return S_OK;}
  auto handler=Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
  [id](HRESULT code,ICoreWebView2Controller* c)->HRESULT{
   if(id!=instance)return S_OK;
   if(FAILED(code)||!c){failView();return S_OK;}
   controller=c;
   if(FAILED(c->get_CoreWebView2(&web))||!web){failView();return S_OK;}
   attach(id);return S_OK;
  });
  if(FAILED(env->CreateCoreWebView2Controller(win,handler.Get())))failView();
  return S_OK;
 });
 if(FAILED(CreateCoreWebView2EnvironmentWithOptions(nullptr,(root/L"Profile").c_str(),nullptr,created.Get())))failView();
}

