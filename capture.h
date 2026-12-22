#pragma once
#include <wincodec.h>
#include <wincrypt.h>
#include <dwmapi.h>
#pragma comment(lib,"windowscodecs.lib")
#pragma comment(lib,"crypt32.lib")
#pragma comment(lib,"dwmapi.lib")

// Encode in memory. No clipboard changes or temporary image files.
inline std::string pngData(HBITMAP bitmap){
 ComPtr<IWICImagingFactory> factory;
 ComPtr<IWICBitmap> image;
 ComPtr<IWICBitmapEncoder> encoder;
 ComPtr<IWICBitmapFrameEncode> frame;
 ComPtr<IStream> stream;
 if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))||
    FAILED(factory->CreateBitmapFromHBITMAP(bitmap,nullptr,WICBitmapIgnoreAlpha,&image))||
    FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&stream))||
    FAILED(factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder))||
    FAILED(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache))||
    FAILED(encoder->CreateNewFrame(&frame,nullptr))||FAILED(frame->Initialize(nullptr))||
    FAILED(frame->WriteSource(image.Get(),nullptr))||FAILED(frame->Commit())||FAILED(encoder->Commit()))return {};
 STATSTG info{};HGLOBAL block{};
 if(FAILED(stream->Stat(&info,STATFLAG_NONAME))||info.cbSize.QuadPart>24000000||
    FAILED(GetHGlobalFromStream(stream.Get(),&block)))return {};
 DWORD count=info.cbSize.LowPart,len=4*((count+2)/3)+1;
 std::string data(len,0);
 auto bytes=static_cast<BYTE*>(GlobalLock(block));
 if(!bytes)return {};
 BOOL ok=CryptBinaryToStringA(bytes,count,CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,data.data(),&len);
 GlobalUnlock(block);
 if(!ok)return {};
 data.resize(len);return data;
}
inline std::string captureMonitor(HWND hwnd,BYTE opacity){
 MONITORINFO m{sizeof(m)};
 if(!GetMonitorInfo(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&m))return {};
 RECT r=m.rcMonitor;
 int w=r.right-r.left,h=r.bottom-r.top;
 HDC desktop=GetDC(nullptr);
 if(!desktop)return {};
 HDC dc=CreateCompatibleDC(desktop);
 HBITMAP bmp=CreateCompatibleBitmap(desktop,w,h);
 auto prev=SelectObject(dc,bmp);
 bool ok=false;
 if(prev&&SetLayeredWindowAttributes(hwnd,0,0,LWA_ALPHA)){
  ok=SUCCEEDED(DwmFlush())&&BitBlt(dc,0,0,w,h,desktop,r.left,r.top,SRCCOPY|CAPTUREBLT);
  SetLayeredWindowAttributes(hwnd,0,opacity,LWA_ALPHA);
 }
 if(prev)SelectObject(dc,prev);
 DeleteDC(dc);ReleaseDC(nullptr,desktop);
 std::string data;
 try{if(ok)data=pngData(bmp);}catch(...){}
 DeleteObject(bmp);return data;
}
