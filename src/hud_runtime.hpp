#pragma once
#include "plugin_lifetime.hpp"
#include <d3d9.h>
#include "dango/native_hud.hpp"
#include "diagnostics.hpp"
#include "overlay_window.hpp"
#include "module_host.hpp"
#include "dango/source_camera.hpp"
#include "present_broker/runtime.hpp"
namespace visual::hudruntime {
inline dango::hud::NativeHud hud;
inline modules::Host* features=nullptr;
inline bool (*pollDemand)()=nullptr;
inline void configurePollDemand(bool(*needed)()){pollDemand=needed;}
inline void configureModules(modules::Host& host){features=&host;}
inline bool effectsNeeded(){return features&&features->needsOverlay();}
inline std::atomic<unsigned long> presents{0},frames{0};
inline std::atomic<const char*> paintStatus{"No Present callback"};
inline l4npresent::Endpoint endpoint;
inline IDirect3DDevice9* stateOwner=nullptr;
inline IDirect3DStateBlock9* stateBlock=nullptr;
inline D3DCAPS9 stateCaps{};
inline void releaseState() noexcept {if(stateBlock)stateBlock->Release();stateBlock=nullptr;stateOwner=nullptr;}
inline bool stateReady(IDirect3DDevice9* d){
 if(stateOwner!=d){releaseState();if(FAILED(d->GetDeviceCaps(&stateCaps)))return false;stateOwner=d;}
 if(!stateBlock&&(FAILED(d->CreateStateBlock(D3DSBT_ALL,&stateBlock))||!stateBlock))return false;
 return SUCCEEDED(stateBlock->Capture());
}
inline BOOL WINAPI enter(void*) noexcept {
 if(visual::lifetime::closing.load())return FALSE;
 visual::lifetime::callbacks.fetch_add(1);
 if(visual::lifetime::closing.load()){visual::lifetime::callbacks.fetch_sub(1);return FALSE;}return TRUE;
}
inline void WINAPI leave(void*) noexcept {visual::lifetime::callbacks.fetch_sub(1);}
inline HRESULT WINAPI prepare(void*,const l4npresent::Frame* f){
 ++presents;auto device=f->device;hud.pollHotkey(device);
 const bool polling=features&&(!pollDemand||pollDemand());
 static bool wasPolling=false;
 if(features&&(polling||wasPolling)){
  auto camera=std::atomic_load(&source_camera::snapshot);
  features->pollOverlay(*camera,polling&&(GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0,hud.isOpen(),polling&&overlaywindow::foregroundGame(device));
 }
 wasPolling=polling;
 const bool requested=hud.isOpen()||effectsNeeded();
 if(!requested){if(stateBlock)releaseState();paintStatus="HUD closed";return S_FALSE;}
 paintStatus=hud.isOpen()?"HUD requested":"Overlay requested";return S_OK;
}
// Unlike the legacy nested Present, the next client may immediately use
// this device. Restore RTs, depth, viewport and the complete D3D state.
struct DrawState {
 IDirect3DDevice9* d;IDirect3DStateBlock9* block;
 l4npresent::Ref<IDirect3DSurface9> target,depth;
 std::array<l4npresent::Ref<IDirect3DSurface9>,3> extra;
 unsigned count=0;D3DVIEWPORT9 viewport{};bool captured=false,scene=false;
 HRESULT restored=S_OK;bool done=false;
 explicit DrawState(IDirect3DDevice9* device):d(device),block(stateBlock){}
 bool capture(){
  if(FAILED(d->GetViewport(&viewport))||FAILED(d->GetRenderTarget(0,&target.p))||!target.p)return false;
  auto hr=d->GetDepthStencilSurface(&depth.p);if(FAILED(hr)&&hr!=D3DERR_NOTFOUND)return false;
  count=stateCaps.NumSimultaneousRTs>4?3:stateCaps.NumSimultaneousRTs>0?stateCaps.NumSimultaneousRTs-1:0;
  for(unsigned i=0;i<count;++i){hr=d->GetRenderTarget(i+1,&extra[i].p);if(FAILED(hr)&&hr!=D3DERR_NOTFOUND)return false;}
  captured=true;return true;
 }
 void check(HRESULT hr) noexcept{if(FAILED(hr)&&SUCCEEDED(restored))restored=hr;}
 HRESULT restore() noexcept {
  if(done)return restored;done=true;
  if(scene){check(d->EndScene());scene=false;}
  if(captured){
   check(d->SetDepthStencilSurface(nullptr));
   for(unsigned i=0;i<count;++i)check(d->SetRenderTarget(i+1,nullptr));
   check(d->SetRenderTarget(0,target.p));
   for(unsigned i=0;i<count;++i)check(d->SetRenderTarget(i+1,extra[i].p));
   check(d->SetDepthStencilSurface(depth.p));check(block->Apply());check(d->SetViewport(&viewport));
  }
  return restored;
 }
 ~DrawState(){restore();}
};
inline HRESULT WINAPI draw(void*,const l4npresent::Draw* f){
 auto d=f->frame.device;
 if(!stateReady(d)){paintStatus="Overlay state capture unavailable";return S_FALSE;}
 DrawState guard(d);if(!guard.capture()){paintStatus="Overlay state capture unavailable";return S_FALSE;}
 HRESULT result=S_OK;
 try{
  result=[&]()->HRESULT{
   HRESULT hr=d->SetDepthStencilSurface(nullptr);if(FAILED(hr))return hr;
   for(unsigned i=0;i<guard.count;++i){hr=d->SetRenderTarget(i+1,nullptr);if(FAILED(hr))return hr;}
   hr=d->SetRenderTarget(0,f->back);if(FAILED(hr))return hr;
   D3DVIEWPORT9 viewport{0,0,f->desc.Width,f->desc.Height,0,1};
   hr=d->SetViewport(&viewport);if(FAILED(hr))return hr;
   hr=d->BeginScene();if(FAILED(hr))return hr;guard.scene=true;
   if(features)features->drawOverlay(d,float(f->desc.Width),float(f->desc.Height));
   hud.frame(d,float(f->desc.Width),float(f->desc.Height));++frames;paintStatus="Overlay frame submitted";
   return S_OK;
  }();
 }catch(...){result=E_FAIL;}
 auto restored=guard.restore();if(FAILED(restored))result=E_UNEXPECTED;
 if(FAILED(result)){paintStatus="Overlay transaction failed";if(features)features->unavailable("overlay transaction failed");}
 return result;
}
inline void WINAPI finish(void*,std::uint32_t outcome) noexcept {
 if(outcome==l4npresent::RestoreFailed)paintStatus="Present Broker suspended: restore failed";
 else if(outcome==l4npresent::DrawFailed)paintStatus="Present Broker discarded overlay frame";
 else if(outcome==l4npresent::Skipped)paintStatus="Present Broker skipped overlay";
}
inline HRESULT WINAPI deviceCreated(void*,IDirect3DDevice9* d){
 releaseState();overlaywindow::invalidate();hud.release();if(features)features->deviceCreated(d);return S_OK;
}
inline HRESULT WINAPI beforeReset(void*,IDirect3DDevice9*,const D3DPRESENT_PARAMETERS*,BOOL){releaseState();overlaywindow::invalidate();hud.beforeReset();return S_OK;}
inline HRESULT WINAPI afterReset(void*,IDirect3DDevice9*,HRESULT hr,BOOL){hud.afterReset(hr);return S_OK;}
inline void created(IDirect3DDevice9* d){
 visual::lifetime::Guard guard;if(!guard||!d)return;
 const l4npresent::Client client{sizeof(l4npresent::Client),l4npresent::Version,l4npresent::Visual,nullptr,&enter,&leave,&prepare,&draw,&finish,&deviceCreated,&beforeReset,&afterReset};
 auto hr=endpoint.connect(client,d);
 if(SUCCEEDED(hr))diagnostics::write(endpoint.host?"Present Broker V1: HOST Visual":"Present Broker V1: CLIENT Visual");
 else {paintStatus="Present Broker unavailable; native Present retained";diagnostics::write("Present Broker V1: Visual attach failed, no competing hook installed");}
}
inline bool disconnect(bool wait=true){
 if(!wait)return SUCCEEDED(endpoint.disconnect());
 const auto until=GetTickCount64()+1000;
 do{auto hr=endpoint.disconnect();if(SUCCEEDED(hr))return true;if(hr!=E_PENDING||l4npresent::dispatchDepth)return false;Sleep(1);}while(GetTickCount64()<until);
 return false;
}
inline void stop(){releaseState();overlaywindow::invalidate();hud.shutdown();}
}
