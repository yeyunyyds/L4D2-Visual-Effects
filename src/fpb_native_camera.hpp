#pragma once
// Shared read-only camera probes, consumed by Native policy and diagnostic.
// No new game hooks. Only the exact verified Input query can be invoked,
// on the existing game render thread, and only after dependency checks.
#include "first_person_body_patch.hpp"
#include "module_verification.hpp"
#include "dango/source_entities.hpp"
#include <array>
#include <atomic>
#include <limits>
#include <cstring>
#include <cmath>
#include <cstdio>
namespace visual::firstperson::nativecamera {
inline bool inputCode(std::uint32_t image) {
 constexpr unsigned char expected[]={0x55,0x8b,0xec,0x56,0x8b,0xf1,0xe8,0x45,0xe6,0x14,0x00,0x84,0xc0,0x74,0x07,0x33,0xc0,0x5e,0x5d,0xc2,0x04,0x00,0x8b,0x45,0x08,0x83,0xf8,0xff,0x75,0x11,0x50,0x8b,0xce,0xe8,0xfa,0x33,0x00,0x00,0x0f,0xb6,0x40,0x7d,0x5e,0x5d,0xc2,0x04,0x00,0x69,0xc0,0xcc,0x00,0x00,0x00,0x0f,0xb6,0x84,0x30,0xb1,0x00,0x00,0x00,0x5e,0x5d,0xc2,0x04,0x00};
 unsigned char actual[sizeof(expected)]{};
 return source_entities::reader.read(image+0x12e0c0,actual,sizeof(actual))&&!std::memcmp(actual,expected,sizeof(expected));
}

inline bool playerCameraCode(std::uint32_t image,std::uint32_t entity) {
 auto& r=source_entities::reader;using source_entities::wire::load;
 constexpr unsigned char prefix[]={0xf3,0x0f,0x10,0x81,0x30,0x26,0x00,0x00,0x0f,0x2e,0x05};
 constexpr unsigned char middle[]={0x9f,0xf6,0xc4,0x44,0x7a,0x33,0x8b,0x81,0x2c,0x14,0x00,0x00,0x83,0xf8,0xff,0x74,0x25,0x8b,0x15};
 constexpr unsigned char suffix[]={0x8b,0xc8,0x81,0xe1,0xff,0x0f,0x00,0x00,0x03,0xc9,0x8d,0x4c,0xca,0x04,0x85,0xc9,0x74,0x0d,0xc1,0xe8,0x0c,0x39,0x41,0x04,0x75,0x05,0x83,0x39,0x00,0x75,0x03,0x33,0xc0,0xc3,0xb8,0x01,0x00,0x00,0x00,0xc3};
 unsigned char bytes[78]{};
 std::uint32_t zeroAddr=0,listAddr=0,vt=0,method=0;
 float zero=1;
 if(!load(r,entity,vt)||vt!=image+branch::PrimaryTableRva||
    !load(r,vt+0x3ec,method)||method!=image+0x25cc70||
    !r.read(method,bytes,sizeof(bytes)))return false;
 std::memcpy(&zeroAddr,bytes+11,4);std::memcpy(&listAddr,bytes+34,4);
 if(std::memcmp(bytes,prefix,sizeof(prefix))||std::memcmp(bytes+15,middle,sizeof(middle))||
    std::memcmp(bytes+38,suffix,sizeof(suffix))||
    zeroAddr!=image+0x52f328||listAddr!=image+0x6c50a8||!load(r,zeroAddr,zero)||zero!=0.f)return false;
 // The other virtual function computes, smooths and applies camera displacement.
 constexpr unsigned char displacement[]={0xf3,0x0f,0x10,0x86,0x48,0x26,0x00,0x00,0xf3,0x0f,0x10,0x8e,0x4c,0x26,0x00,0x00,0xf3,0x0f,0x10,0x96,0x50,0x26,0x00,0x00,0xf3,0x0f,0x58,0x07,0xf3,0x0f,0x58,0x4f,0x04,0xf3,0x0f,0x58,0x57,0x08};
 return load(r,vt+0x5b0,method)&&method==image+0x256840&&
    r.read(image+0x256d0a,bytes,sizeof(displacement))&&!std::memcmp(bytes,displacement,sizeof(displacement));
}

struct Profile {
 std::uint32_t image=0;
 bool input=false,player=false;
};
// Game thread initializes the profile; draw threads only consume its
// published image and capability bits. Live identity is checked separately.
inline std::atomic<std::uint32_t> profileImage{0};
inline std::atomic<unsigned> profileBits{0};
inline Profile profile(std::uint32_t entity,bool initialize) noexcept {
 auto module=source_camera::clientModule;
 if(!module||GetModuleHandleW(L"client.dll")!=module)return {};
 const auto image=std::uint32_t(std::uintptr_t(module));
 if(profileImage.load(std::memory_order_acquire)==image){
  const auto bits=profileBits.load(std::memory_order_acquire);
  return {image,(bits&1)!=0,(bits&2)!=0};
 }
 if(!initialize||!entity||!visual::verifiedModuleFile(module,"4d01ed9fb856d57ce549b8587c386f361083ee581b001295fac0eff4c835d52d"))return {};
 const bool input=inputCode(image),player=playerCameraCode(image,entity);
 // A bad live player vtable must not permanently poison the image cache.
 if(player){profileBits.store(unsigned(input)|2u,std::memory_order_release);profileImage.store(image,std::memory_order_release);}
 return {image,input,player};
}
struct Player {
 int external=-1,viewEntityLive=-1;
 std::uint32_t viewEntity=0xffffffffu;
 float distance=std::numeric_limits<float>::quiet_NaN();
};
inline Player readPlayer(Profile p,std::uint32_t entity) noexcept {
 Player out;auto& r=source_entities::reader;using source_entities::wire::load;
 if(!p.player||!entity||std::uint64_t(entity)+0x2634>0x100000000ull)return out;
 std::uint32_t vt=0,query=0;
 if(!load(r,entity,vt)||vt!=p.image+branch::PrimaryTableRva||
    !load(r,vt+0x3ec,query)||query!=p.image+0x25cc70)return out;
 float d=0;if(!load(r,entity+0x2630,d)||!std::isfinite(d)||std::abs(d)>100000.f)return out;
 out.distance=d;
 if(load(r,entity+0x142c,out.viewEntity)){
  if(out.viewEntity==0xffffffffu)out.viewEntityLive=0;
  else {
   std::uint32_t list=0;source_entities::wire::Entry entry{};
   const auto off=4u+(out.viewEntity&4095u)*16u;
   if(load(r,p.image+0x6c50a8,list)&&list&&
      std::uint64_t(list)+off+sizeof(entry)<=0x100000000ull&&load(r,list+off,entry))
    out.viewEntityLive=int(entry.entity&&entry.serial==(out.viewEntity>>12));
  }
 }
 out.external=d!=0.f?1:out.viewEntityLive;
 return out;
}
struct Input {
 int result=-1,slot0=-1,slot1=-1;
 unsigned checks=0;
 std::uint32_t object=0,vt=0,col=0,query=0;
 const char* reason="profile";
 std::array<float,6> offsets;
 Input(){offsets.fill(std::numeric_limits<float>::quiet_NaN());}
};
inline bool validPtr(std::uint32_t p,unsigned size) noexcept {
 return p&&std::uint64_t(p)+size<=0x100000000ull&&source_camera::readable(reinterpret_cast<void*>(std::uintptr_t(p)),size);
}
inline bool inModule(std::uint32_t ptr,HMODULE module) noexcept {
 return module&&source_camera::owns(reinterpret_cast<void*>(std::uintptr_t(ptr)),module);
}
// The original game-mode query uses the mp_gamemode ConVar and the
// registered IMatchExt interface. Verify the live code including relocations
// and the external virtual target's module, rather than calling an arbitrary
// replacement. Unknown providers are left to the Hybrid fallback.
inline bool guardReady(std::uint32_t image) noexcept {
 auto& r=source_entities::reader;using source_entities::wire::load;
 unsigned char actual[81]{};
 unsigned char expected[]={0xf7,0x05,0,0,0,0,0x00,0x10,0x00,0x00,0x74,0x07,0xb8,0,0,0,0,0xeb,0x11,0xa1,0,0,0,0,0x8b,0x40,0x24,0x85,0xc0,0x75,0x05,0xb8,0,0,0,0,0x8b,0x0d,0,0,0,0,0x8b,0x11,0x50,0x8b,0x42,0x10,0xff,0xd0,0x85,0xc0,0x74,0x18,0x6a,0x00,0x68,0,0,0,0,0x8b,0xc8,0xe8,0xac,0x94,0x15,0x00,0x85,0xc0,0x7e,0x06,0xb8,0x01,0x00,0x00,0x00,0xc3,0x33,0xc0,0xc3};
 auto relocate=[&](unsigned i,unsigned rva){auto value=image+rva;std::memcpy(expected+i,&value,4);};
 relocate(2,0x7c48b4);relocate(13,0x546318);relocate(20,0x7c48bc);relocate(32,0x52f3ab);relocate(38,0x735eac);relocate(57,0x5be970);
 if(!r.read(image+0x27c710,actual,sizeof(expected))||std::memcmp(actual,expected,sizeof(expected)))return false;
 std::uint32_t flags=0,parent=0,modeName=0,iface=0,vt=0,fn=0;
 if(!load(r,image+0x7c48b4,flags))return false;
 if(!(flags&0x1000u)){
  if(!load(r,image+0x7c48bc,parent)||!validPtr(parent,0x28)||!load(r,parent+0x24,modeName))return false;
  if(modeName&&source_entities::wire::text(r,modeName,128).empty()){
   char c=0;if(!load(r,modeName,c)||c!=0)return false;
  }
 }
 if(!load(r,image+0x735eac,iface)||!validPtr(iface,4)||!load(r,iface,vt)||!validPtr(vt,0x14)||
    !load(r,vt+0x10,fn)||!source_camera::executable(reinterpret_cast<void*>(std::uintptr_t(fn))))return false;
 return inModule(fn,GetModuleHandleW(L"matchmaking.dll"))||inModule(fn,GetModuleHandleW(L"matchmaking_ds.dll"))||
        inModule(fn,source_camera::clientModule)||inModule(fn,source_camera::engineModule);
}
inline bool splitReady(std::uint32_t image) noexcept {
 auto engine=source_camera::engineModule;
 if(!engine||GetModuleHandleW(L"engine.dll")!=engine||
    !visual::verifiedModuleFile(engine,"d451800729322f25bfc65d58a408edb4f4243a8ea8c26fabccbba4bc7ecc1db3"))return false;
 auto e=std::uint32_t(std::uintptr_t(engine));auto& r=source_entities::reader;using source_entities::wire::load;
 unsigned char code[45]{};
 unsigned char wanted[]={0x55,0x8b,0xec,0x8b,0x45,0x08,0x56,0x8b,0xf1,0x83,0xf8,0xff,0x75,0x10,0x8b,0x0d,0,0,0,0,0x8b,0x01,0x8b,0x90,0xf8,0x01,0x00,0x00,0xff,0xd2,0x69,0xc0,0xcc,0x00,0x00,0x00,0x8d,0x44,0x30,0x34,0x5e,0x5d,0xc2,0x04,0x00};
 auto addr=image+0x735e3c;std::memcpy(wanted+16,&addr,4);
 if(!r.read(image+0x1314e0,code,sizeof(wanted))||std::memcmp(code,wanted,sizeof(wanted)))return false;
 std::uint32_t obj=0,vt=0,fn=0,split=0,svt=0,sfn=0;
 if(!load(r,addr,obj)||obj!=std::uint32_t(std::uintptr_t(source_camera::engine))||
    !validPtr(obj,4)||!load(r,obj,vt)||!validPtr(vt,0x1fc)||!load(r,vt+0x1f8,fn)||fn!=e+0x5e070)return false;
 unsigned char thunk[]={0x8b,0x0d,0,0,0,0,0x8b,0x01,0x8b,0x50,0x14,0xff,0xe2};
 addr=e+0x4268e4;std::memcpy(thunk+2,&addr,4);
 return r.read(fn,code,sizeof(thunk))&&!std::memcmp(code,thunk,sizeof(thunk))&&
        load(r,addr,split)&&validPtr(split,4)&&load(r,split,svt)&&validPtr(svt,0x18)&&
        load(r,svt+0x14,sfn)&&sfn==e+0x82fa0&&
        source_camera::executable(reinterpret_cast<void*>(std::uintptr_t(sfn)));
}
inline Input readInput(Profile p,bool callNative) noexcept {
 Input out;auto& r=source_entities::reader;using source_entities::wire::load;
 if(!p.input)return out;
 out.checks|=1;out.reason="global";
 if(!load(r,p.image+0x6e2f04,out.object)||out.object!=p.image+0x7b23d0)return out;
 out.checks|=2;out.reason="vtable";
 if(!load(r,out.object,out.vt)||out.vt<4||!validPtr(out.vt-4,0x80))return out;
 out.checks|=4;out.reason="rtti";
 // Exact object + original RTTI + original query slot are enough. The
 // unrelated camera setters/offset slots may legitimately be intercepted.
 if(!load(r,out.vt-4,out.col)||(out.col!=p.image+0x69b3d0&&out.col!=p.image+0x6918e8))return out;
 out.checks|=8;out.reason="query";
 if(!load(r,out.vt+0x78,out.query)||out.query!=p.image+0x12e0c0||
    !source_camera::executable(reinterpret_cast<void*>(std::uintptr_t(out.query))))return out;
 out.checks|=16;out.reason="slot-read";
 for(unsigned slot=0;slot<2;++slot){
  const auto base=out.object+slot*0xcc;
  std::uint8_t value=0;
  if(load(r,base+0xb1,value)&&value<=1){(slot?out.slot1:out.slot0)=int(value);out.checks|=32u<<slot;}
  for(unsigned axis=0;axis<3;++axis){float v=0;
   if(load(r,base+0xb4+axis*4,v)&&std::isfinite(v)&&std::abs(v)<100000.f)out.offsets[slot*3+axis]=v;}
 }
 if(out.slot0==0&&out.slot1==0){out.result=0;out.reason="both-zero";return out;}
 if(out.slot0<0||out.slot1<0)return out;
 out.reason="query-not-called";
 if(!callNative)return out;
 if(!guardReady(p.image)){out.reason="mode-guard";return out;}
 out.checks|=128;
 const int slot=out.slot0==out.slot1?0:-1;
 if(slot==-1&&!splitReady(p.image)){out.reason="split-chain";return out;}
 out.checks|=256;
 // Original query is int __thiscall(void*, int), not a guessed getter.
 // For equal slots use an explicit slot to avoid touching TLS. Mixed slots
 // require the verified original active-slot chain on the game render thread.
 using Query=int(__thiscall*)(void*,int);
 auto value=reinterpret_cast<Query>(std::uintptr_t(out.query))(reinterpret_cast<void*>(std::uintptr_t(out.object)),slot);
 if(value==0||value==1){out.result=value;out.reason=slot<0?"native-active-slot":"native-equal-slots";out.checks|=512;}
 else out.reason="query-value";
 return out;
}
inline std::atomic<int> decisionInput{-1},decisionPlayer{-1};
inline std::atomic<const char*> decisionInputReason{"not-sampled"};
inline void resetDecision() noexcept {decisionInput=-1;decisionPlayer=-1;decisionInputReason="not-sampled";}
struct Decision {int input=-1,player=-1;};
inline Decision sample(std::uint32_t entity,bool callNative=true) noexcept {
 auto p=profile(entity,true);auto i=readInput(p,callNative);auto player=readPlayer(p,entity);
 decisionInput=i.result;decisionPlayer=player.external;decisionInputReason=i.reason;
 return {i.result,player.external};
}
} // namespace visual::firstperson::nativecamera
