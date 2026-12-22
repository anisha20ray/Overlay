#pragma once
#include <filesystem>
#include <string>
#include <functional>
using Sink=std::function<void(std::string,int,std::string)>;
std::string startPhone(std::filesystem::path,std::string,Sink);
void stopPhone();
bool record();
void cancelRecording();
void transcribe(std::filesystem::path,Sink);

void phoneSent(int requestId);
void phoneStatus(const std::wstring&);

void phoneThrough(bool);

void phoneControls(int,int);

void phoneExit(int);

void phoneVisible(bool);
