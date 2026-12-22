#pragma once
#include <mmsystem.h>
#include <winhttp.h>
#include <wincred.h>

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <thread>
#pragma comment(lib,"winhttp.lib")
#pragma comment(lib,"winmm.lib")
#pragma comment(lib,"credui.lib")
#pragma comment(lib,"advapi32.lib")

namespace sarvam {
constexpr wchar_t target[]=L"NativeOverlay/Sarvam";
inline std::wstring key(){
 PCREDENTIALW credential=nullptr;
 if(!CredReadW(target,CRED_TYPE_GENERIC,0,&credential))return {};
 std::wstring result(reinterpret_cast<wchar_t*>(credential->CredentialBlob),credential->CredentialBlobSize/sizeof(wchar_t));
 CredFree(credential);
 return result;
}
inline bool keyConfigured=false;
inline bool editKey(HWND parent){
 CREDUI_INFOW ui{sizeof(ui),parent,L"Paste your Sarvam subscription key into Password.",L"Sarvam API key"};
 wchar_t user[128]=L"Sarvam",secret[512]{};
 BOOL save=FALSE;
 if(CredUIPromptForCredentialsW(&ui,target,nullptr,0,user,128,secret,512,&save,
    CREDUI_FLAGS_GENERIC_CREDENTIALS|CREDUI_FLAGS_ALWAYS_SHOW_UI|CREDUI_FLAGS_DO_NOT_PERSIST)!=NO_ERROR)return false;
 CREDENTIALW credential{};
 credential.Type=CRED_TYPE_GENERIC;
 credential.TargetName=const_cast<wchar_t*>(target);
 credential.CredentialBlob=reinterpret_cast<BYTE*>(secret);
 credential.CredentialBlobSize=DWORD(wcslen(secret)*sizeof(wchar_t));
 credential.Persist=CRED_PERSIST_LOCAL_MACHINE;
 bool ok=*secret&&CredWriteW(&credential,0);
 SecureZeroMemory(secret,sizeof(secret));
 if(ok)keyConfigured=true;
 return ok;
}
inline HWAVEIN mic{};
constexpr size_t blockSize=3200;
struct Buffer{std::array<char,blockSize> bytes{};WAVEHDR hdr{};};
inline std::array<Buffer,8> buffers;
inline size_t next=0;
inline std::deque<std::string> history,outgoing;
inline std::mutex mutex;
inline std::condition_variable cv;

inline std::atomic<bool> active=false,ending=false,done=true;
inline std::jthread worker;
inline std::recursive_mutex captureLock;
inline std::atomic<int> lookback{4};
inline std::jthread captureWorker;
inline void stopMic(){std::lock_guard lock(captureLock);
 if(mic){
  waveInReset(mic);
  for(auto& b:buffers)if(b.hdr.dwFlags&WHDR_PREPARED)waveInUnprepareHeader(mic,&b.hdr,sizeof(b.hdr));
  waveInClose(mic);mic=nullptr;
 }
 history.clear();
}
inline bool startMic(){std::lock_guard lock(captureLock);
 if(mic)return true;
 WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,16000,32000,2,16,0};
 if(waveInOpen(&mic,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL))return false;
 next=0;
 for(auto& b:buffers){
  b.hdr={};b.hdr.lpData=b.bytes.data();b.hdr.dwBufferLength=DWORD(b.bytes.size());
  if(waveInPrepareHeader(mic,&b.hdr,sizeof(b.hdr))||waveInAddBuffer(mic,&b.hdr,sizeof(b.hdr))){stopMic();return false;}
 }
 if(waveInStart(mic)){stopMic();return false;}
 return true;
}
inline void poll(int seconds){std::lock_guard lock(captureLock);
 if(!mic)return;
 for(size_t i=0;i<buffers.size();++i){
  auto& b=buffers[next];
  if(!(b.hdr.dwFlags&WHDR_DONE))break;
  std::string audio(b.bytes.data(),b.hdr.dwBytesRecorded);
  if(!audio.empty()){
   history.push_back(audio);
   while(history.size()>size_t(std::clamp(seconds,0,15)*10))history.pop_front();
   if(active&&!ending){
    std::lock_guard lock(mutex);
    if(outgoing.size()<300)outgoing.push_back(std::move(audio));
    else worker.request_stop();
    cv.notify_one();
   }
  }
  if(waveInAddBuffer(mic,&b.hdr,sizeof(b.hdr))){stopMic();worker.request_stop();return;}
  next=(next+1)%buffers.size();
 }
}
inline void startPolling(){
 captureWorker=std::jthread([](std::stop_token stop){
  while(!stop.stop_requested()){
   poll(lookback.load());std::this_thread::sleep_for(std::chrono::milliseconds(15));
  }
 });
}
inline bool buffering(){std::lock_guard lock(captureLock);return mic!=nullptr;}
struct Internet {
 HINTERNET handle{};
 ~Internet(){if(handle)WinHttpCloseHandle(handle);}
};
inline bool start(std::wstring secret,std::wstring model,std::wstring language,std::wstring stream,Sink sink){
 std::lock_guard capture(captureLock);
 if(secret.empty()||secret.find_first_of(L"\r\n")!=secret.npos||!done||!mic)return false;
 {std::lock_guard lock(mutex);outgoing=history;}
 ending=false;done=false;active=true;
 worker=std::jthread([=](std::stop_token cancel){
  using namespace std::chrono_literals;
  bool success=false;
  try{
   Internet session{WinHttpOpen(L"NativeOverlay",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0)};
   if(!session.handle)throw 0;
   WinHttpSetTimeouts(session.handle,5000,5000,5000,5000);
   Internet host{WinHttpConnect(session.handle,L"api.sarvam.ai",443,0)};
   if(!host.handle)throw 0;
   auto path=L"/speech-to-text-realtime/ws?sample_rate=16000&encoding=linear16&model="+model+L"&language_code="+language+L"&stream_type="+stream;
   Internet request{WinHttpOpenRequest(host.handle,L"GET",path.c_str(),nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE)};
   auto header=L"API-SUBSCRIPTION-KEY: "+secret;
   if(!request.handle||!WinHttpSetOption(request.handle,WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET,nullptr,0)||
      !WinHttpSendRequest(request.handle,header.c_str(),DWORD(header.size()),nullptr,0,0,0)||
      !WinHttpReceiveResponse(request.handle,nullptr)||cancel.stop_requested())throw 0;
   Internet socket{WinHttpWebSocketCompleteUpgrade(request.handle,0)};
   if(!socket.handle)throw 0;
   std::atomic<bool> readerDone=false,finished=false;
   std::jthread reader([&]{
    try{
     std::array<char,8192> chunk{};
     std::string event;
     std::map<int,std::string> final,partial;
     while(!cancel.stop_requested()){
      DWORD bytes=0;WINHTTP_WEB_SOCKET_BUFFER_TYPE type{};
      if(WinHttpWebSocketReceive(socket.handle,chunk.data(),DWORD(chunk.size()),&bytes,&type)||
         type==WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE)break;
      event.append(chunk.data(),bytes);
      if(event.size()>262144)break;
      if(type!=WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE)continue;
      auto j=Config::parse(event,nullptr,false);event.clear();
      if(!j.is_object())continue;
      auto tag=j.value("event",std::string{});
      if(tag=="session.end"){finished=true;break;}
      if(tag=="error"&&j.value("is_fatal",true))break;
      if(tag!="transcript.partial"&&tag!="transcript.final")continue;
      auto index=j.value("utterance_idx",0);
      auto text=j.value("text",std::string{});
      if(tag=="transcript.final"){final[index]=text;partial.erase(index);}
      else if(!final.contains(index))partial[index]=text;
      auto all=partial;all.insert(final.begin(),final.end());
      std::string draft;
      for(auto& [i,part]:all)if(!part.empty()){
       if(!draft.empty())draft+=' ';
       draft+=part;
      }
      if(!cancel.stop_requested())sink("sarvamDraft",0,std::move(draft));
     }
    }catch(...){}
    readerDone=true;
   });
   while(!cancel.stop_requested()&&!readerDone){
    std::string audio;
    {
     std::unique_lock lock(mutex);
     cv.wait_for(lock,100ms,[&]{return ending||!outgoing.empty()||cancel.stop_requested();});
     if(!outgoing.empty()){audio=std::move(outgoing.front());outgoing.pop_front();}
    }
    if(!audio.empty()){
     if(WinHttpWebSocketSend(socket.handle,WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE,audio.data(),DWORD(audio.size())))break;
    }else if(ending){
     char end[]=R"({"event":"end"})";
     if(!WinHttpWebSocketSend(socket.handle,WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE,end,sizeof(end)-1)){
      auto deadline=std::chrono::steady_clock::now()+5s;
      while(!readerDone&&!cancel.stop_requested()&&std::chrono::steady_clock::now()<deadline)std::this_thread::sleep_for(20ms);
     }
     break;
    }
   }
   if(!readerDone){
    WinHttpWebSocketShutdown(socket.handle,WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS,nullptr,0);
    while(!readerDone){
     CancelSynchronousIo(reader.native_handle());
     std::this_thread::sleep_for(15ms);
    }
   }
   reader.join();
   success=finished;
  }catch(...){}
  active=false;
  {std::lock_guard lock(mutex);outgoing.clear();}
  if(!cancel.stop_requested())sink(success?"sarvamDone":"sarvamError",0,{});
  done=true;
 });
 return true;
}
inline void cancel(){std::lock_guard lock(captureLock);
 worker.request_stop();cv.notify_one();
}
}

