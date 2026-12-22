#include <atomic>
#include <algorithm>
#include <utility>
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <iphlpapi.h>
#include <bcrypt.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <thread>
#include "api.h"
namespace net=boost::asio;
namespace beast=boost::beast;
namespace http=beast::http;
namespace ws=beast::websocket;
using tcp=net::ip::tcp;
using Error=boost::system::error_code;
static std::atomic<int> mode{0},delayMs{350},repeatMs{60},required{3};
static std::atomic<bool> sarvamSelected{false};
void phoneAudioSource(bool selected){sarvamSelected=selected;}
void phoneMode(int m,int delay,int interval,int tapsNeeded){mode=m;delayMs=delay;repeatMs=interval;required=tapsNeeded;}
static std::atomic<bool> pass{false};
static std::atomic<int> opacity{100},taps{0};
static std::atomic<int> closing{0};
static std::atomic<bool> shown{true};
void phoneVisible(bool visible){shown=visible;}
void phoneExit(int left){closing=left;}
void phoneControls(int pct,int count){opacity=pct;taps=count;}
void phoneThrough(bool b){pass=b;}
static std::atomic<int> indicator{0};
static std::atomic<int> sentRequest{0};
void phoneSent(int requestId){sentRequest=requestId;}
void phoneStatus(const std::wstring& msg){
 indicator=msg==L"Clearing"?10:msg==L"Draft cleared"?11:msg==L"Check attachment"?7:msg==L"Image attached"?8:msg==L"Attaching"?9:msg.starts_with(L"Listening")?1:msg==L"Preparing"||msg==L"Transcribing"?2:
 msg==L"Send clicked"?3:msg==L"Starting mic"?4:msg==L"Check mic"||msg==L"Mic unavailable"?5:msg==L"Check draft"?6:0;
}
namespace {
net::io_context io;
std::unique_ptr<tcp::acceptor> listener;
std::jthread worker;
std::string host,path,page;
Sink deliver;
std::string address(){
 ULONG size=16384;
 std::vector<unsigned char> data(size);
 for(int i=0;i<3;i++){
  auto adapters=reinterpret_cast<IP_ADAPTER_ADDRESSES*>(data.data());
  auto code=GetAdaptersAddresses(AF_INET,0,nullptr,adapters,&size);
  if(code==ERROR_BUFFER_OVERFLOW){data.resize(size);continue;}
  if(code)break;
  std::string fallback;
  for(auto a=adapters;a;a=a->Next)if(a->OperStatus==IfOperStatusUp)
   for(auto u=a->FirstUnicastAddress;u;u=u->Next){
    auto ip=net::ip::address_v4(ntohl(reinterpret_cast<sockaddr_in*>(u->Address.lpSockaddr)->sin_addr.s_addr)).to_string();
    if(ip=="192.168.137.1")return ip;
    if(a->Description && wcsstr(a->Description,L"Wi-Fi Direct") && ip.starts_with("192.168.") && ip.ends_with(".1"))fallback=ip;
   }
  return fallback;
 }
 return {};
}
std::string key(std::filesystem::path file){
 if(!std::filesystem::exists(file)){
  unsigned char bytes[16];
  if(BCryptGenRandom(nullptr,bytes,sizeof bytes,BCRYPT_USE_SYSTEM_PREFERRED_RNG))return {};
  std::string k;
  for(auto b:bytes)k+="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"[b&63];
  std::ofstream out(file,std::ios::binary);
  out<<k;
  out.close();
  if(!out)return {};
 }
 std::string k;
 std::ifstream in(file);
 in>>k;
 if(k.size()<8||k.size()>64||k.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_")!=std::string::npos)return {};
 return k;
}
struct Session:std::enable_shared_from_this<Session>{
 std::string reply;
 ws::stream<beast::tcp_stream> socket;
 beast::flat_buffer buffer{16384};
 http::request_parser<http::empty_body> parser;
 http::response<http::string_body> response;
 explicit Session(tcp::socket s):socket(std::move(s)){}
 void start(){
  beast::get_lowest_layer(socket).expires_after(std::chrono::seconds(8));
  parser.body_limit(0);
  http::async_read(socket.next_layer(),buffer,parser,[s=shared_from_this()](Error ec,size_t){
   if(!ec)s->request();
  });
 }
 void request(){
  auto& req=parser.get();
  if(req.method()!=http::verb::get||req.target()!=path||req[http::field::host]!=host)return;
  if(!ws::is_upgrade(req)){
   response.result(http::status::ok);
   response.version(11);
   response.set(http::field::content_type,"text/html; charset=utf-8");
   response.set(http::field::cache_control,"no-store");
   response.set("Referrer-Policy","no-referrer");
   response.set("X-Frame-Options","DENY");
   response.keep_alive(false);
   response.body()=page;
   response.prepare_payload();
   http::async_write(socket.next_layer(),response,[s=shared_from_this()](Error,size_t){});
   return;
  }
  if(req[http::field::origin]!="http://"+host)return;
  beast::get_lowest_layer(socket).expires_never();
  socket.set_option(ws::stream_base::timeout::suggested(beast::role_type::server));
  socket.read_message_max(8192);
  socket.async_accept(req,[s=shared_from_this()](Error ec){if(!ec)s->read();});
 }
 void read(){
  socket.async_read(buffer,[s=shared_from_this()](Error ec,size_t){
   if(ec||!s->socket.got_text())return;
   auto j=nlohmann::json::parse(beast::buffers_to_string(s->buffer.data()),nullptr,false);
   s->buffer.consume(s->buffer.size());
   if(!j.is_object())return;
   if(j["op"]=="ping"){
    static const char* labels[]={"Ready","Listening","Preparing","Send clicked","Starting mic","Check mic","Check draft","Check attachment","Image attached","Attaching","Clearing","Draft cleared"};
    const char* label=labels[indicator.load()];
    s->reply=std::string(label)+(pass.load()?"|On":"|Off")+"|"+std::to_string(opacity.load())+"|"+std::to_string(taps.load())+"|"+std::to_string(closing.load())+(shown.load()?"|visible":"|hidden")+"|"+std::to_string(mode.load())+"|"+std::to_string(delayMs.load())+"|"+std::to_string(repeatMs.load())+"|"+std::to_string(required.load())+"|"+std::to_string(sentRequest.load())+(sarvamSelected?"|Sarvam":"|Built-in");
    s->socket.async_write(net::buffer(s->reply),[s](Error e,size_t){if(!e)s->read();});
    return;
   }
   auto& v=j["value"];
   if(j["op"]=="scroll"&&v.is_number_integer())deliver("phone",std::clamp(v.get<int>(),-900,900),{});
   if(j["op"]=="opacity"&&v.is_number_integer()&&v>=22&&v<=100)deliver("opacity",0,std::to_string(v.get<int>()));
   if(j["op"]=="cancelExit"&&closing.load())deliver("cancelExit",0,{});
   if(j["op"]=="through")deliver("toggleClickThrough",0,{});
   if(j["op"]=="clear")deliver("clear",0,{});
   if(j["op"]=="shot")deliver("shot",0,{});
   if(j["op"]=="visibility")deliver("toggleVisibility",0,{});
   if(j["op"]=="move"&&v.is_string()){
    auto direction=v.get<std::string>();
    if(direction=="Up"||direction=="Down"||direction=="Left"||direction=="Right")
     deliver("move"+direction,0,{});
   }
   if(j["op"]=="resize"&&v.is_string()){
    auto side=v.get<std::string>();
    if(side=="w+"||side=="w-"||side=="h+"||side=="h-")deliver("resize",0,side);
   }
   if(j["op"]=="audioSource"&&(v=="Built-in"||v=="Sarvam"))deliver("audioSource",0,v.get<std::string>());
   if(j["op"]=="listen")deliver("phoneListen",0,{});
   if(j["op"]=="draft"&&v.is_string())deliver("draft",0,v.get<std::string>());
   if(j["op"]=="ask"&&v.is_string())deliver("askAI",j.value("requestId",nlohmann::json{}).is_number_integer()?j["requestId"].get<int>():0,v.get<std::string>());
   s->read();
  });
 }
};
void acceptNext(){
 listener->async_accept([](Error ec,tcp::socket peer){
  if(ec==net::error::operation_aborted)return;
  acceptNext();
  if(!ec)std::make_shared<Session>(std::move(peer))->start();
 });
}
}
void stopPhone(){
 io.stop();
 if(worker.joinable())worker.join();
 listener.reset();
}
std::string startPhone(std::filesystem::path root,std::string html,Sink sink){
 try{
  auto k=key(root/"phone-control-key"),ip=address();
  if(k.empty()||ip.empty()||html.empty())return {};
  if(io.stopped())io.restart();
  host=ip+":8765";path="/c/"+k;page=std::move(html);deliver=std::move(sink);
  listener=std::make_unique<tcp::acceptor>(io,tcp::endpoint(net::ip::make_address_v4(ip),8765),false);
  acceptNext();
  worker=std::jthread([]{while(!io.stopped()){try{io.run();}catch(...){}}});
  return "http://"+host+path;
 }catch(...){stopPhone();return {};}
}


