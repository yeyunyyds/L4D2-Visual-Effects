#pragma once
#include "first_person_shadow_policy.hpp"
#include "plugin_lifetime.hpp"
namespace visual::firstperson::shadow {
// Verified x86 client layout. Only the per-view opaque list is compacted.
struct List {unsigned char prefix[0x14];Entry groups[3][4096];int counts[3];};
struct Setup {void* world;List* list;unsigned char unused[0x24];int view;};
static_assert(offsetof(Setup,view)==0x2c&&offsetof(List,counts)==0x18014);
using Build=void(__thiscall*)(void*,const Setup&);
inline std::atomic<Build> original{nullptr};
inline std::atomic<bool> installed{false},enabled{false};
inline std::atomic<unsigned> views{0},removed{0};
inline void** table=nullptr;
inline void __fastcall hook(void* self,void*,const Setup& info){
 lifetime::Guard guard;
 original.load()(self,info);
 if(!guard||!enabled||info.view!=7||!info.list||frameDrawPath.load()!=presentation::Path::Full)return;
 try{
  nativecontext::NativeView view;
  if(!nativecontext::readView(view)||view.id!=7)return;
  ++views;
  const auto body=localBase.load()+4u;
  effects::Context ctx;
  if(probeShoulder.load()==1||!effects::select(body,ctx)||ctx.plan!=presentation::Path::Full||!ctx.options->suppressShadow)return;
  if(readAction(ctx.base,actionOffset.load())==1)return;
  auto* list=info.list;
  MEMORY_BASIC_INFORMATION region{};
  if(!VirtualQuery(list,&region,sizeof(region))||region.State!=MEM_COMMIT||
     (region.Protect!=PAGE_READWRITE&&region.Protect!=PAGE_EXECUTE_READWRITE)||
     reinterpret_cast<uintptr_t>(list)+sizeof(List)>reinterpret_cast<uintptr_t>(region.BaseAddress)+region.RegionSize)return;
  if(exclude(list->groups[0],list->counts[0],body))++removed;
 }catch(...){}
}
inline void sync(bool wanted){
 enabled=wanted;
 if(wanted==installed.load())return;
 static ULONGLONG retry=0;
 if(wanted){
  const auto b=nativecontext::image.load();
  if(!b||!nativecontext::viewProfile||GetTickCount64()<retry)return;
  retry=GetTickCount64()+2000;
  uint32_t object=0,vt=0,fn=0;
  unsigned char bytes[8]{};
  constexpr unsigned char signature[]={0x55,0x8b,0xec,0xb8,0x64,0xa0,0x01,0x00};
  if(!nativecontext::readAt(b+0x6c5110,object)||!object||!nativecontext::readAt(object,vt)||
     vt!=b+0x564c94||!nativecontext::readAt(vt+13*4,fn)||fn!=b+0xc2010||
     !nativecontext::readAt(fn,bytes)||std::memcmp(bytes,signature,sizeof(bytes)))return;
  table=reinterpret_cast<void**>(vt);original=reinterpret_cast<Build>(fn);
 }
 auto before=reinterpret_cast<void*>(original.load()),after=reinterpret_cast<void*>(&hook);
 if(!table||!source_camera::readable(table,14*4)||!render::patch(table,13,wanted?before:after,wanted?after:before))return;
 retry=0;installed=wanted;
 source_camera::log(std::string("FPB shadow filter ")+(wanted?"installed":"removed")+" views="+std::to_string(views.load())+" excluded="+std::to_string(removed.load()));
}
}
