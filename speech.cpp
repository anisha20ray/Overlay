#include "api.h"
#ifdef LOCAL_WHISPER
#include <windows.h>
#include <mmsystem.h>
#include <whisper.h>
#include <vector>
#include <memory>
#include <algorithm>
#include <thread>
namespace {
HWAVEIN input{};
WAVEHDR header{};
std::vector<short> samples(16000*120);
std::jthread task;
void finish(){
 if(!input)return;
 waveInReset(input);
 waveInUnprepareHeader(input,&header,sizeof header);
 waveInClose(input);
 input=nullptr;
}
}
bool record(){
 WAVEFORMATEX format{WAVE_FORMAT_PCM,1,16000,32000,2,16,0};
 if(input||waveInOpen(&input,WAVE_MAPPER,&format,0,0,CALLBACK_NULL))return false;
 header={};
 header.lpData=reinterpret_cast<char*>(samples.data());
 header.dwBufferLength=DWORD(samples.size()*2);
 if(waveInPrepareHeader(input,&header,sizeof header)||waveInAddBuffer(input,&header,sizeof header)||waveInStart(input)){
  finish();return false;
 }
 return true;
}
void cancelRecording(){
 finish();
 std::fill(samples.begin(),samples.end(),0);
}
void transcribe(std::filesystem::path model,Sink done){
 finish();
 std::vector<float> audio(header.dwBytesRecorded/2);
 for(size_t i=0;i<audio.size();++i)audio[i]=samples[i]/32768.f;
 cancelRecording();
 task=std::jthread([audio=std::move(audio),model,done]{
  std::string text;
  try{
   whisper_log_set([](enum ggml_log_level,const char*,void*){},nullptr);
   auto options=whisper_context_default_params();
   options.use_gpu=false;
   std::unique_ptr<whisper_context,decltype(&whisper_free)> ctx(whisper_init_from_file_with_params(model.string().c_str(),options),whisper_free);
   auto p=whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
   p.print_progress=p.print_realtime=p.print_timestamps=p.print_special=false;
   if(ctx && audio.size()>3200 && !whisper_full(ctx.get(),p,audio.data(),int(audio.size())))
    for(int i=0;i<whisper_full_n_segments(ctx.get());i++)text+=whisper_full_get_segment_text(ctx.get(),i);
  }catch(...){text.clear();}
  done("result",0,text);
 });
}
#else
bool record(){return false;}
void cancelRecording(){}
void transcribe(std::filesystem::path,Sink){}
#endif

