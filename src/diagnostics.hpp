#pragma once
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <atomic>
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
inline void writeLevel(const std::string& text,logging::Level level) noexcept {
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
            <<" pid="<<GetCurrentProcessId()<<" tick="<<GetTickCount64()<< (level==logging::Level::Debug?" [DEBUG] ":" [INFO] ")<<text<<'\n';
        file.flush();writable=bool(file);
        OutputDebugStringA((std::string(level==logging::Level::Debug?"L4D2Visual [DEBUG]: ":"L4D2Visual [INFO]: ")+text+"\n").c_str());
    }catch(...){writable=false;OutputDebugStringA("L4D2Visual: file log write failed\n");}
}
inline void write(const std::string& text) noexcept {writeLevel(text,logging::Level::Info);}
inline void debug(const std::string& text) noexcept {writeLevel(text,logging::Level::Debug);}
}
