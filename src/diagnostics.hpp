#pragma once
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <atomic>
#include <array>
#include <cstring>
#include "log_settings.hpp"
namespace visual::diagnostics {
inline std::mutex mutex;
inline std::filesystem::path path;
inline std::atomic<bool> writable{false};
// Extended retention is restricted to the FPB action-camera diagnostic build.
#ifdef VISUAL_FPB_ACTION_DIAGNOSTIC
inline constexpr auto rotationBytes=64u*1024u*1024u;
#else
inline constexpr auto rotationBytes=4u*1024u*1024u;
#endif
inline void writeLevel(const std::string& text,logging::Level level,ULONGLONG observedTick=0) noexcept {
    if(level==logging::Level::Debug&&!logging::periodicDebugEnabled())return;
    try {
        std::lock_guard<std::mutex> lock(mutex);
        if(path.empty()) {
            HMODULE module{};wchar_t name[32768]{};
            if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(&writeLevel),&module)&&GetModuleFileNameW(module,name,32768)) {
                auto dir=std::filesystem::path(name).parent_path()/L"L4D2Visual";
                std::filesystem::create_directories(dir);path=dir/L"L4D2Visual.log";
            }
        }
        static ULONGLONG nextSizeCheck=0;auto now=GetTickCount64();
        if(now>=nextSizeCheck){nextSizeCheck=now+1000;std::error_code error;auto bytes=std::filesystem::file_size(path,error);
            if(!error&&bytes>=rotationBytes){auto previous=path;previous.replace_filename(L"L4D2Visual.previous.log");
                if(!MoveFileExW(path.c_str(),previous.c_str(),MOVEFILE_REPLACE_EXISTING)){writable=false;return;}}
        }
        SYSTEMTIME t{};GetLocalTime(&t);
        std::ofstream file(path,std::ios::app|std::ios::binary);
        file<<t.wYear<<'-'<<t.wMonth<<'-'<<t.wDay<<' '<<t.wHour<<':'<<t.wMinute<<':'<<t.wSecond
            <<" pid="<<GetCurrentProcessId()<<" tick="<<(observedTick?observedTick:now)<< (level==logging::Level::Debug?" [DEBUG] ":" [INFO] ")<<text<<'\n';
        file.flush();writable=bool(file);
        OutputDebugStringA((std::string(level==logging::Level::Debug?"L4D2Visual [DEBUG]: ":"L4D2Visual [INFO]: ")+text+"\n").c_str());
    }catch(...){writable=false;OutputDebugStringA("L4D2Visual: file log write failed\n");}
}
inline void write(const std::string& text) noexcept {writeLevel(text,logging::Level::Info);}
inline void debug(const std::string& text) noexcept {writeLevel(text,logging::Level::Debug);}
// Studio callbacks enqueue bounded messages without waiting for the log writer.
inline std::mutex deferredMutex;
struct QueuedDebug {
 ULONGLONG tick=0;
 std::array<char,512> message{};
};
inline std::array<QueuedDebug,32> deferredDebug{};
inline std::size_t deferredCount=0;
inline std::atomic<unsigned> deferredDropped{0};
inline void queueDebug(const char* message) noexcept {
 if(!logging::periodicDebugEnabled())return;
 std::unique_lock<std::mutex> lock(deferredMutex,std::try_to_lock);
 if(!lock||deferredCount==deferredDebug.size()){
  deferredDropped.fetch_add(1,std::memory_order_relaxed);return;
 }
 auto& item=deferredDebug[deferredCount++];
 item.tick=GetTickCount64();
 std::strncpy(item.message.data(),message,item.message.size()-1);
 item.message.back()='\0';
}
inline void flushQueuedDebug(){
 decltype(deferredDebug) pending;
 std::size_t count=0;
 {
  std::lock_guard<std::mutex> lock(deferredMutex);
  count=deferredCount;
  for(std::size_t i=0;i<count;++i)pending[i]=deferredDebug[i];
  deferredCount=0;
 }
 for(std::size_t i=0;i<count;++i)writeLevel(pending[i].message.data(),logging::Level::Debug,pending[i].tick);
 const auto dropped=deferredDropped.exchange(0,std::memory_order_relaxed);
 if(dropped)debug("Studio debug messages dropped: "+std::to_string(dropped));
}

}
