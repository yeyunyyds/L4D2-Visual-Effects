#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mutex>
#include <sstream>
#include <thread>
#include <process.h>
#include "plugin_lifetime.hpp"
#include <chrono>
#include "l4n/l4n_plugin.h"
#include "feature_composition.hpp"
#include "log_settings.hpp"
#ifdef VISUAL_FPB_ACTION_DIAGNOSTIC
#include "fpb_action_diagnostic.hpp"
#endif
#ifndef VISUAL_BUILD_VERSION
#define VISUAL_BUILD_VERSION "1.1.4"
#endif
static_assert(sizeof(void*)==4,"L4N requires Windows x86");
namespace {
using namespace visual::ui;
std::mutex appearanceMutex;
dango::hud::Appearance appearance;
void note(const std::string& s){visual::diagnostics::write(s);}
std::atomic<bool> shutdownPending{false};
void retryDeferredShutdown();
bool cameraCaptureNeeded(){
 visual::lifetime::Guard guard;if(!guard)return false;
 if(!visual::firstperson::native::restoredVerified.load()||
    visual::logging::periodicDebugEnabled()||visual::hudruntime::hud.isOpen()||
    visual::freecamera::requested.load()||visual::freecamera::externalSession.load()||
    visual::firstperson::effectiveEnabled()||
    source_entities::enabled.load()||std::atomic_load(&source_entities::followRequest)->enabled)return true;
 // Every remaining entity consumer declares its demand through the frozen host.
 return visual::features::host().needsEntities()||visual::features::host().needsCombat();
}
void onFrame(const dango::GameCameraFrame& frame){
 if(visual::lifetime::closing.load()){
  if(shutdownPending.load())retryDeferredShutdown();
  return;
 }
 visual::lifetime::Guard guard;if(!guard)return;
 auto& modules=visual::features::host();visual::features::prepareRender();
 source_entities::combatRequested=modules.needsCombat();
 source_entities::browseRequested=modules.needsEntities();
 const bool localNeeded=visual::firstperson::effectiveEnabled()||(visual::freecamera::enabled()&&visual::freecamera::externalSession.load()&&visual::freecamera::bodyClear.load());
 const int localIndex=localNeeded&&frame.active?visual::localplayer::index():-1;
 source_entities::localRequestedIndex=localIndex>0?unsigned(localIndex):0;
 {[[maybe_unused]] visual::perf::Scope measure(visual::perf::Metric::EntityCapture);source_entities::onFrame(frame);if(frame.active&&(visual::firstperson::effectiveEnabled()||visual::features::host().needsCombat()))visual::nativecontext::prepare();}
 {[[maybe_unused]] visual::perf::Scope measure(visual::perf::Metric::ModuleFrame);modules.frame(frame);}
 visual::features::finishRender();
 static const char* lastNativeStatus=nullptr;const auto currentNativeStatus=visual::nativecontext::status.load();
 if(currentNativeStatus!=lastNativeStatus){lastNativeStatus=currentNativeStatus;note("Native context: "+visual::nativecontext::report());}
#ifdef VISUAL_FPB_ACTION_DIAGNOSTIC
 visual::firstperson::actiondiag::post(frame);
#endif
}
std::string buildMenu(std::uintptr_t id){
 if(id==9001)return "\"菜单\" {"+item(u8"外观设置",9000)+
  item(visual::logging::periodicDebugEnabled()?u8"日志级别：Debug（周期详细诊断开启）":u8"日志级别：Info（周期详细诊断关闭）",896)+
  item(u8"保存设置",101)+"}";
 auto page=visual::features::host().page(id);if(page)return *page;
 return "\"L4D2Visual " VISUAL_BUILD_VERSION "\" {"+visual::features::host().rootItems()+
  item(u8"菜单",9001)+item(u8"保存设置",101)+"}";
}
void action(std::uintptr_t id){
 visual::lifetime::Guard guard;if(!guard)return;
 if(id==896){
  auto next=visual::logging::toggle();
  saveMessage=next==visual::logging::Level::Debug?u8"周期 Debug 诊断已开启，保存设置后持久化":u8"已恢复 Info，周期诊断已关闭；保存后持久化";
  note(next==visual::logging::Level::Debug?"Log level DEBUG: periodic diagnostics enabled":"Log level INFO: periodic diagnostics disabled");
  return;
 }
 if(visual::features::host().action(id))return;
 if(id==101){saveRequested=true;saveMessage=u8"已提交保存";}
}
void closed(){}
std::string notice(){return saveMessage.load();}
void appearanceChanged(const dango::hud::Appearance& a){std::lock_guard<std::mutex> l(appearanceMutex);appearance=a;saveMessage=u8"菜单外观未保存";}
const char* __cdecl openMenu(void*){visual::lifetime::Guard guard;if(!guard)return nullptr;visual::hudruntime::hud.open();return nullptr;}
void shutdownFromEngine();
class Plugin final:public IL4NPlugin {
 std::atomic<bool> stopStarted{false};HANDLE worker=nullptr;
 void connect(){visual::lifetime::Guard guard;if(!guard)return;source_camera::shutdownListener=shutdownFromEngine;source_camera::logger=note;source_camera::frameListener=onFrame;source_camera::captureDemand=cameraCaptureNeeded;
 source_camera::actionPreRender=+[]{
   visual::lifetime::Guard guard;if(!guard)return;
   visual::firstperson::compatibilityPreRender(visual::freecamera::enabled());
#ifdef VISUAL_FPB_ACTION_DIAGNOSTIC
   visual::firstperson::actiondiag::pre();
#endif
 };
#ifdef VISUAL_FPB_ACTION_DIAGNOSTIC
 visual::render::actionDrawObserver=visual::firstperson::actiondiag::draw;
#endif
 if(!source_camera::clientModule)source_camera::clientModule=GetModuleHandleW(L"client.dll");if(!source_camera::engineModule)source_camera::engineModule=GetModuleHandleW(L"engine.dll");source_camera::connect();visual::render::connect();}
 // Periodic per-target and interface snapshots are DEBUG-only; INFO events stay active.
 static void periodicDebug(std::string& previous,ULONGLONG& last,ULONGLONG& lastPoll,ULONGLONG now){
   if(now-lastPoll>=2000){lastPoll=now;
   auto f=std::atomic_load(&source_entities::snapshot);std::ostringstream state;
   state<<"render="<<visual::render::status.load()<<" studioProfile="<<visual::render::studioProfile.load()<<" engineObserver="<<visual::render::engineObserverBound.load()<<" camera="<<source_camera::status()<<" entities="<<f->status<<" records="<<f->records.size()<<" modelLookup="<<f->modelLookup<<" engine="<<visual::render::engineCalls<<" studio="<<visual::render::studioCalls<<" HUD="<<visual::hudruntime::paintStatus.load()<<" presents="<<visual::hudruntime::presents<<" nativeView="<<visual::nativecontext::status.load()<<" nativeSamples="<<visual::nativecontext::nativeSamples.load()<<" nativeCompare="<<visual::nativecontext::comparisons.load()<<" nativeMismatch="<<visual::nativecontext::disagreements.load()<<" nativeSecondary="<<visual::nativecontext::secondarySkips.load()<<" playerMode="<<visual::nativecontext::playerMode.load()<<" tankNative="<<visual::nativecontext::tankHits.load()<<"/"<<visual::nativecontext::tankChecks.load()<<" hudFrames="<<visual::hudruntime::frames<<visual::features::host().diagnostics();
   if(now-last>=2000 && (visual::firstperson::effectiveEnabled()||visual::features::host().needsCombat()||state.str()!=previous)){
    visual::diagnostics::debug(state.str());for(const auto& check:f->bindingChecks)visual::diagnostics::debug("Entity binding: "+check);previous=state.str();last=now;
   }
   }

 }
 static void diagnostics(){
  std::string previous;ULONGLONG last=0,lastPoll=0;
  bool previousDebug=false;
#ifdef VISUAL_PERF_DIAGNOSTICS
  ULONGLONG nextPerf=GetTickCount64()+5000;
#endif
  while(!visual::lifetime::closing.load()){
   {[[maybe_unused]] visual::perf::Scope measure(visual::perf::Metric::ModuleTick);visual::features::host().tick(GetTickCount64());}
#ifdef VISUAL_PERF_DIAGNOSTICS
   if(GetTickCount64()>=nextPerf){note(visual::perf::report());nextPerf=GetTickCount64()+5000;}
#endif
 #ifdef VISUAL_FPB_ACTION_DIAGNOSTIC
   visual::firstperson::actiondiag::flush(false);
 #endif
   if(saveRequested.exchange(false)){try{dango::hud::Appearance a;{std::lock_guard<std::mutex> l(appearanceMutex);a=appearance;}nlohmann::json j={{"preset",a.preset},{"step",a.step},{"opacity",a.opacity},{"font",a.font},{"x",a.x},{"y",a.y},{"f10",a.f10},{"centerY",a.centerY}};visual::features::host().save(j);visual::logging::writeSettings(j);auto path=visual::diagnostics::path.parent_path()/L"hud.json";auto tmp=path;tmp+=L".tmp";{std::ofstream o(tmp);o<<j.dump(2);o.flush();if(!o)throw std::runtime_error("HUD settings write failed");}if(!MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("HUD settings rename failed");saveMessage=u8"菜单设置已保存";note("HUD appearance saved");}catch(const std::exception& e){saveMessage=u8"保存失败，请查看日志";note(e.what());}}
   bool debug=visual::logging::periodicDebugEnabled();
   if(debug){
    if(!previousDebug){last=lastPoll=0;previous.clear();}
    periodicDebug(previous,last,lastPoll,GetTickCount64());
   }
   if(debug||previousDebug)visual::diagnostics::flushQueuedDebug();
   previousDebug=debug;
   std::this_thread::sleep_for(std::chrono::milliseconds(visual::features::host().pollInterval()));
  }
 }

static unsigned __stdcall workerMain(void*){try{diagnostics();}catch(...){}return 0;}
public:
 Plugin(){HMODULE pinned=nullptr;if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,reinterpret_cast<LPCWSTR>(&note),&pinned)){visual::lifetime::requestStop();return;}note("=== L4D2Visual " VISUAL_BUILD_VERSION " startup ===");note("DLL directory: "+visual::diagnostics::path.parent_path().parent_path().u8string());source_camera::logger=note;visual::hudruntime::hud.configure(buildMenu,action,closed,notice,note,appearanceChanged);visual::features::install();
  try{std::ifstream file(visual::diagnostics::path.parent_path()/L"hud.json");if(file){nlohmann::json j;file>>j;visual::logging::level.store(visual::logging::readLevel(j),std::memory_order_relaxed);visual::features::host().load(j);appearance.preset=std::min(3u,j.value("preset",0u));appearance.step=std::clamp(j.value("step",8u),1u,64u);appearance.opacity=std::clamp(j.value("opacity",.48f),.05f,1.f);appearance.font=std::clamp(j.value("font",22.f),12.f,48.f);appearance.x=j.value("x",8.f);appearance.y=j.value("y",14.f);appearance.f10=j.value("f10",false);appearance.centerY=j.value("centerY",true);visual::hudruntime::hud.loadAppearance(appearance);}}catch(const std::exception& e){note(std::string("HUD settings load failed: ")+e.what());}
  worker=reinterpret_cast<HANDLE>(_beginthreadex(nullptr,0,&workerMain,nullptr,0,nullptr));if(!worker){visual::lifetime::requestStop();note("Visual worker start failed");}}
 const char* GetName()override{return "L4D2Visual";}
 const char* GetVersion()override{return VISUAL_BUILD_VERSION;}
 void OnModuleLoaded(const char* name,uintptr_t handle)override{visual::lifetime::Guard guard;if(!guard||!name)return;std::string n(name);if(n=="client"||n=="client.dll")source_camera::clientModule=reinterpret_cast<HMODULE>(handle);if(n=="engine"||n=="engine.dll")source_camera::engineModule=reinterpret_cast<HMODULE>(handle);note("Module loaded: "+n);connect();}
 void OnGameLaunch()override{visual::lifetime::Guard guard;if(!guard)return;note("OnGameLaunch");connect();}
 void OnD3DDeviceCreated(void* d,bool dxvk)override{visual::lifetime::Guard guard;if(!guard)return;note(std::string("OnD3DDeviceCreated dxvk=")+(dxvk?"yes":"no"));visual::hudruntime::created(static_cast<IDirect3DDevice9*>(d));}
 const char* RequestHudMenu(bool title)override{visual::lifetime::Guard guard;if(!guard)return nullptr;if(title)return "L4D2Visual " VISUAL_BUILD_VERSION "";visual::hudruntime::hud.open();static std::string entry;std::ostringstream address;address<<"0x"<<std::hex<<reinterpret_cast<uintptr_t>(&openMenu);entry="\"L4D2Visual\" { \"打开视觉效果菜单\" { \"callback\" \""+address.str()+"\" } }";return entry.c_str();}
 // Destructor/host teardown can run under Loader Lock: atomics only.
 void requestStop() noexcept {
  if(!visual::lifetime::closing.exchange(true))shutdownPending=true;
  visual::freecamera::apiLive=false;
 }
 // Called by Source Shutdown, a later Source frame or the explicit export.
 void stop(bool wait=true){
  requestStop();
  if(stopStarted.exchange(true))return;
  shutdownPending=true;
  const auto deadline=GetTickCount64()+(wait?1000u:0u);
  while(visual::lifetime::callbacks.load()&&GetTickCount64()<deadline)Sleep(1);
  if(visual::lifetime::callbacks.load()){
   if(wait)note("Visual shutdown deferred: callbacks in flight; module retained");
   stopStarted=false;return;
  }

  // The Source frame owns native restoration. Complete it even if the
  // diagnostics worker or Present transaction is still draining.
  const bool gateRestored=visual::firstperson::native::disable();
  if(!gateRestored){
   if(wait)note("Visual shutdown deferred: native restoration unconfirmed");
   stopStarted=false;return;
  }
  if(worker){
   if(WaitForSingleObject(worker,wait?2500u:0u)!=WAIT_OBJECT_0){
    if(wait)note("Visual shutdown deferred: worker not stopped; module retained");
    stopStarted=false;return;
   }
   CloseHandle(worker);worker=nullptr;
  }
  if(!visual::hudruntime::disconnect(wait)){
   if(wait)note("Visual shutdown deferred: Present Broker transaction active");
   stopStarted=false;return;
  }
  visual::features::host().quiesce();visual::features::host().stop();visual::features::disconnectRender();source_entities::combatRequested=false;visual::hudruntime::stop();visual::render::stop();source_entities::browseRequested=false;source_camera::frameListener=nullptr;source_camera::shutdownListener=nullptr;source_camera::stop();
  shutdownPending=false;
  source_camera::actionPreRender=nullptr;
 #ifdef VISUAL_FPB_ACTION_DIAGNOSTIC
  visual::render::actionDrawObserver=nullptr;visual::firstperson::actiondiag::flush(true);
 #endif
  visual::diagnostics::flushQueuedDebug();
  note("Native context final: "+visual::nativecontext::report()+" classCache="+std::to_string(source_entities::classCacheHits.load())+"/"+std::to_string(source_entities::classCacheMisses.load())+" targetRead="+std::to_string(source_entities::targetRead.load())+" targetSkipped="+std::to_string(source_entities::targetSkipped.load())+" engineInstall/remove/conflict="+std::to_string(visual::render::engineInstalls.load())+"/"+std::to_string(visual::render::engineRemoves.load())+"/"+std::to_string(visual::render::engineConflicts.load()));
  note("Visual shutdown complete");
 }
 ~Plugin()override{requestStop();}
};
Plugin& instance(){static Plugin* object=new Plugin;return *object;}
void shutdownFromEngine(){instance().stop();}
void retryDeferredShutdown(){instance().stop(false);}
}
#if defined(__GNUC__) && !defined(_MSC_VER)
// Explicit nine-slot MSVC x86 adapter, matching the reference plugin.
namespace {
void* __fastcall destroy(void* self,void*,unsigned){instance().requestStop();return self;}
unsigned __fastcall version(void*,void*){return 2;}
const char* __fastcall name(void*,void*){return instance().GetName();}
const char* __fastcall release(void*,void*){return instance().GetVersion();}
void __fastcall module(void*,void*,const char* n,std::uintptr_t h){instance().OnModuleLoaded(n,h);}
void __fastcall launch(void*,void*){instance().OnGameLaunch();}
void __fastcall d3d(void*,void*,void*){}
void __fastcall device(void*,void*,void* d,bool dxvk){instance().OnD3DDeviceCreated(d,dxvk);}
const char* __fastcall menu(void*,void*,bool title){return instance().RequestHudMenu(title);}
void* table[]={reinterpret_cast<void*>(&destroy),reinterpret_cast<void*>(&version),reinterpret_cast<void*>(&name),reinterpret_cast<void*>(&release),reinterpret_cast<void*>(&module),reinterpret_cast<void*>(&launch),reinterpret_cast<void*>(&d3d),reinterpret_cast<void*>(&device),reinterpret_cast<void*>(&menu)};
struct Object{void** vtable;} object{table};
}
extern "C" __declspec(dllexport) IL4NPlugin* GetL4NPluginInstance(){instance();return reinterpret_cast<IL4NPlugin*>(&object);}
#else
extern "C" __declspec(dllexport) IL4NPlugin* GetL4NPluginInstance(){return &instance();}
#endif

/* Optional, versioned C ABI: DangoMusic never hooks ClientMode itself.
 * Calls only accept poses after explicit user consent in the Visual menu. */
extern "C" uint32_t L4D2VISUAL_CAMERA_CALL L4D2VisualCameraGetVersion(void){
 return L4D2VISUAL_CAMERA_ABI_VERSION;
}
extern "C" int L4D2VISUAL_CAMERA_CALL L4D2VisualCameraSetExternalActive(int enabled){
 return visual::freecamera::requestExternal(enabled!=0)?1:0;
}
extern "C" int L4D2VISUAL_CAMERA_CALL L4D2VisualCameraSetPose(const L4D2VisualCameraPoseV1* pose){
 return visual::freecamera::publishExternalPose(pose)?1:0;
}
extern "C" int L4D2VISUAL_CAMERA_CALL L4D2VisualCameraGetStatus(L4D2VisualCameraStatusV1* output){
 return visual::freecamera::statusExternal(output)?1:0;
}

extern "C" int L4D2VISUAL_CAMERA_CALL L4D2VisualCameraGetPose(L4D2VisualCameraPoseV1* output){
 return visual::freecamera::getExternalPose(output)?1:0;
}

extern "C" int L4D2VISUAL_CAMERA_CALL L4D2VisualCameraSetInitialIdle(uint32_t seconds){return visual::freecamera::setExternalInitialIdle(seconds)?1:0;}
extern "C" int L4D2VISUAL_CAMERA_CALL L4D2VisualCameraSetNativeOnInput(int enabled){return visual::freecamera::setExternalNativeOnInput(enabled!=0)?1:0;}
extern "C" __declspec(dllexport) void L4D2VisualShutdown(){instance().stop();}
