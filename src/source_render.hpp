#include "plugin_lifetime.hpp"
#pragma once
#include <windows.h>
#include <atomic>
#include <map>
#include <mutex>
#include "dango/source_entities.hpp"
#include "studio_pose.hpp"
#include "studio_cache.hpp"
#include "studio_draw_context.hpp"
#include <unordered_map>
#include "render_profile.hpp"
#include "module_verification.hpp"
#include "studio_profiles.hpp"

namespace visual::render {
using dango::Vec3;
struct DrawState {std::uint32_t header,hardware,renderable,modelToWorld,decals,flags,lod;};
struct ModelInfo {
    Vec3 origin,angles;
    std::uint32_t renderable,model,modelToWorld,lightingOffset,lightingOrigin;
    int flags,index,skin,body,hitbox;
    std::uint16_t instance,padding;
};
static_assert(sizeof(DrawState)==28 && offsetof(ModelInfo,index)==48 && sizeof(ModelInfo)==68);
using EngineDraw=void(__thiscall*)(void*,const DrawState&,const ModelInfo&,Matrix3x4*);
using StudioDraw=void(__thiscall*)(void*,void*,const void*,Matrix3x4*,float*,float*,const Vec3&,int);
inline std::atomic<void(*)(std::uint32_t,int,const Vec3&)> modelObserver{nullptr};
inline std::atomic<void(*)(std::uint32_t,std::uint32_t,const Vec3&)> studioObserver{nullptr};
inline EngineDraw engineOriginal=nullptr;
inline StudioDraw studioOriginal=nullptr;
inline void** engineTable=nullptr;
inline void** studioTable=nullptr;
inline std::atomic<bool> bound{false};
inline std::atomic<unsigned long> engineCalls{0},studioCalls{0};
inline std::atomic<const char*> status{"Waiting for game modules"};
// Draw-only decoration: the original game bone cache is never modified.
using StudioNext=void(*)(void*,Matrix3x4*,const Vec3&);
using StudioDecorator=void(*)(const void*,Matrix3x4*,const Vec3&,int,void*,StudioNext);
inline std::atomic<StudioDecorator> studioDecorator{nullptr};
#ifdef VISUAL_FPB_ACTION_DIAGNOSTIC
inline std::atomic<void(*)(const void*,int,bool)> actionDrawObserver{nullptr};
#endif
inline HMODULE studioModule=nullptr;
inline std::atomic<const char*> studioProfile{u8"尚未匹配"};
template<std::size_t N> bool samples(HMODULE module,const profile::Sample(&list)[N]) {
    for(const auto& sample:list) {
        const auto p=reinterpret_cast<const unsigned char*>(module)+sample.rva;
        if(!source_camera::readable(p,sample.length)){source_camera::log("Render fingerprint unreadable RVA="+std::to_string(sample.rva));return false;}
        for(unsigned i=0;i<sample.length;++i)
            if((p[i]&static_cast<unsigned char>(sample.mask[i]))!=
               (static_cast<unsigned char>(sample.bytes[i])&static_cast<unsigned char>(sample.mask[i]))){source_camera::log("Render fingerprint mismatch RVA="+std::to_string(sample.rva)+" byte="+std::to_string(i));return false;}
    }
    return true;
}
inline bool patch(void** table,unsigned slot,void* expected,void* replacement) {
    DWORD previous{};
    if(!VirtualProtect(table+slot,sizeof(void*),PAGE_READWRITE,&previous))return false;
    auto actual=InterlockedCompareExchangePointer(table+slot,replacement,expected);
    DWORD ignored{};VirtualProtect(table+slot,sizeof(void*),previous,&ignored);
    return actual==expected;
}
struct StudioPassContext {
 void* self;void* results;const void* info;float* flex;float* delayed;int flags;
#ifdef VISUAL_FPB_ACTION_DIAGNOSTIC
 Matrix3x4* before;
#endif
};
inline void studioPass(void* self,void* results,const void* info,Matrix3x4* bones,
                       float* flex,float* delayed,const Vec3& origin,int flags,StudioDecorator decorate){
 StudioPassContext context{self,results,info,flex,delayed,flags
#ifdef VISUAL_FPB_ACTION_DIAGNOSTIC
 ,bones
#endif
 };
 auto continuation=+[](void* data,Matrix3x4* nextBones,const Vec3& nextOrigin){
  auto& c=*static_cast<StudioPassContext*>(data);
 #ifdef VISUAL_FPB_ACTION_DIAGNOSTIC
  if(auto fn=actionDrawObserver.load())fn(c.info,c.flags,nextBones!=c.before);
 #endif
  studioOriginal(c.self,c.results,c.info,nextBones,c.flex,c.delayed,nextOrigin,c.flags);
 };
 if(decorate)
  decorate(info,bones,origin,flags,&context,continuation);
 else continuation(&context,bones,origin);
}
inline void __fastcall engineHook(void* self,void*,const DrawState& state,const ModelInfo& info,Matrix3x4* bones) {
 visual::lifetime::Guard guard;
 if(guard)if(auto observe=modelObserver.load(std::memory_order_acquire)){
  engineCalls.fetch_add(1,std::memory_order_relaxed);
  try{[[maybe_unused]] perf::Scope measure(perf::Metric::EngineObserve);observe(state.header,info.index,info.origin);}catch(...){}
 }
 engineOriginal(self,state,info,bones);
}
inline void __fastcall studioHook(void* self,void*,void* results,const void* info,Matrix3x4* bones,float* flex,float* delayed,const Vec3& origin,int flags){
 visual::lifetime::Guard guard;
 if(!guard){studioOriginal(self,results,info,bones,flex,delayed,origin,flags);return;}
 const auto observe=studioObserver.load(std::memory_order_acquire);
 const auto decorate=studioDecorator.load(std::memory_order_acquire);
 if(!observe&&!decorate){
#ifdef VISUAL_FPB_ACTION_DIAGNOSTIC
  if(auto fn=actionDrawObserver.load())fn(info,flags,false);
#endif
  studioOriginal(self,results,info,bones,flex,delayed,origin,flags);return;
 }
 perf::event(perf::Metric::DrawDispatch);
 studioCalls.fetch_add(1,std::memory_order_relaxed);
 drawcontext::Scope drawScope(info);
 if(observe)try{
  [[maybe_unused]] perf::Scope measure(perf::Metric::StudioObserve);
  std::uint32_t header=0,renderable=0;
  if(drawcontext::read(info,0,header)&&drawcontext::read(info,24,renderable))observe(header,renderable,origin);
 }catch(...){}
 studioPass(self,results,info,bones,flex,delayed,origin,flags,decorate);
}

inline void connect() {
    using namespace source_camera;
    if(bound.load())return;
    auto engineModule=source_camera::engineModule;
    auto clientModule=source_camera::clientModule;
    if(!studioModule)studioModule=GetModuleHandleW(L"studiorender.dll");
    if(!engineModule || !clientModule || !studioModule){status="Waiting for client/engine/studiorender modules";return;}
    status="Render ABI check failed; original drawing retained";
    auto studioBuild=visual::studioabi::select(source_entities::reader,std::uint32_t(reinterpret_cast<std::uintptr_t>(studioModule)));if(!studioBuild){status="Unsupported Studio PE profile; original drawing retained";return;}
    if(!matchesImage(engineModule,EngineTimestamp,EngineImageSize,"visual engine") ||
       !matchesImage(clientModule,ClientTimestamp,ClientImageSize,"visual client"))return;
    if(!verifiedModuleFile(engineModule,"d451800729322f25bfc65d58a408edb4f4243a8ea8c26fabccbba4bc7ecc1db3") ||
       !verifiedModuleFile(clientModule,"4d01ed9fb856d57ce549b8587c386f361083ee581b001295fac0eff4c835d52d") ||
       !verifiedModuleFile(studioModule,studioBuild->sha256)) {
        status="Disk game DLL hash mismatch; render hooks refused";return;
    }
    if(!samples(engineModule,visual::profile::engineSamples) ||
       !samples(clientModule,visual::profile::clientSamples) ||
       !samples(studioModule,visual::profile::studioSamples))
        log("Live code differs from verified disk image; retaining executable callback chain");
    using Factory=void*(__cdecl*)(const char*,int*);
    auto ef=reinterpret_cast<Factory>(GetProcAddress(engineModule,"CreateInterface"));
    auto sf=reinterpret_cast<Factory>(GetProcAddress(studioModule,"CreateInterface"));
    if(!ef || !sf){status="CreateInterface export missing";return;}
    auto e=ef("VEngineModel016",nullptr),s=sf("VStudioRender026",nullptr);
    auto eb=reinterpret_cast<std::uintptr_t>(engineModule),sb=reinterpret_cast<std::uintptr_t>(studioModule);
    if(reinterpret_cast<std::uintptr_t>(e)!=eb+0x604248 || reinterpret_cast<std::uintptr_t>(s)!=sb+studioBuild->object ||
       !readable(e,4)||!readable(s,4)){status="Render interface object mismatch";return;}
    auto et=*reinterpret_cast<void***>(e),st=*reinterpret_cast<void***>(s);
    if(reinterpret_cast<std::uintptr_t>(et)!=eb+0x373864 || reinterpret_cast<std::uintptr_t>(st)!=sb+studioBuild->vtable ||
       !readable(et,20*4)||!readable(st,26*4)){status="Render vtable mismatch";return;}
    // The original file's full hash proves the profiled ABI. Chain the live
    // targets, including existing vtable hooks / inline detours, without bypass.
    if(!executable(et[19]) || !executable(st[25]) ||
       !executable(reinterpret_cast<void*>(eb+0xe0600)) ||
       !executable(reinterpret_cast<void*>(sb+studioBuild->draw))) {
        status="Render callback is not executable; hooks refused";return;
    }
    studioProfile=studioBuild->imageSize==0x453000?u8"原版 Studio（已验证）":u8"旧版 Studio（已验证）";
    log(std::string("Selected Studio ABI profile: ")+studioBuild->name);
    log("Chaining engine callback owner="+targetOwner(et[19])+" studio owner="+targetOwner(st[25]));
    engineOriginal=reinterpret_cast<EngineDraw>(et[19]);studioOriginal=reinterpret_cast<StudioDraw>(st[25]);
    engineTable=et;studioTable=st;
    if(!patch(st,25,reinterpret_cast<void*>(studioOriginal),reinterpret_cast<void*>(&studioHook)))return;
    if(!patch(et,19,reinterpret_cast<void*>(engineOriginal),reinterpret_cast<void*>(&engineHook))) {
        patch(st,25,reinterpret_cast<void*>(&studioHook),reinterpret_cast<void*>(studioOriginal));return;
    }
    bound=true;status="Render hooks installed; awaiting enabled target draws";
    log("Visual DrawModelExecute[19] + Studio DrawModel[25] installed (offline-verified ABI; game test pending)");
}
inline void stop() {
    if(engineTable && source_camera::readable(engineTable,20*4))
        patch(engineTable,19,reinterpret_cast<void*>(&engineHook),reinterpret_cast<void*>(engineOriginal));
    if(studioTable && source_camera::readable(studioTable,26*4))
        patch(studioTable,25,reinterpret_cast<void*>(&studioHook),reinterpret_cast<void*>(studioOriginal));
    bound=false;
}
}
