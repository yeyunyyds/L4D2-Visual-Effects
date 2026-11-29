#pragma once
// Exact supplied 2026 vgui2.dll, PE32. All reads use RPM; no engine virtual
// calls, input events, string contents of edit controls, or VGUI modifications.
#include "free_camera_text_policy.hpp"
#include "module_verification.hpp"
#include <array>
#include <cstring>
#include <cstdint>
#include <cstdio>
namespace visual::freecamera::textinput {
constexpr std::uint32_t InputRva=0x568d0,InputTable=0x457ec,PanelTable=0x47ffc;
template<class T> inline bool read(std::uint64_t at,T& out) noexcept {
 SIZE_T got=0;
 return at&&at+sizeof(T)<=0x100000000ull&&ReadProcessMemory(GetCurrentProcess(),
  reinterpret_cast<const void*>(std::uintptr_t(at)),&out,sizeof(T),&got)&&got==sizeof(T);
}
enum class Kind { Unknown, Other, Text, ChatRoot };
struct TypeCache {std::uint32_t table=0;Kind kind=Kind::Unknown;};
struct Probe {
 HMODULE module=nullptr;bool accepted=false;
 std::uint64_t retryAt=0;
 std::array<TypeCache,16> cache{};unsigned next=0;
 const char* detail="not sampled";
 std::uint32_t panel=0,table=0;
 unsigned context=0;
 // x86 MSVC complete object locator: signature, offset, cdOffset,
 // typeDescriptor, classHierarchyDescriptor. Check bounded base descriptors.
 Kind type(std::uint32_t client) noexcept {
  std::uint32_t vt=0;
  if(!read(client,vt)||vt<4)return Kind::Unknown;
  table=vt;
  for(const auto& c:cache)if(c.table==vt)return c.kind;
  std::uint32_t col=0;
  std::array<std::uint32_t,5> locator{};
  std::array<std::uint32_t,4> hierarchy{};
  if(!read(vt-4,col)||!read(col,locator)||locator[0]!=0||
     !read(locator[4],hierarchy)||hierarchy[0]!=0||!hierarchy[2]||hierarchy[2]>64)return Kind::Unknown;
  Kind result=Kind::Other;
  for(unsigned i=0;i<hierarchy[2];++i){
   std::uint32_t desc=0,td=0;std::array<char,64> name{};
   if(!read(std::uint64_t(hierarchy[3])+4*i,desc)||!read(desc,td)||
      !read(std::uint64_t(td)+8,name))return Kind::Unknown;
   name.back()=0;
   if(!std::strcmp(name.data(),".?AVTextEntry@vgui@@")||
      !std::strcmp(name.data(),".?AVCBaseHudChatEntry@@")){result=Kind::Text;break;}
   if(!std::strcmp(name.data(),".?AVCBaseHudChat@@")||
      !std::strcmp(name.data(),".?AVCHudChat@@"))result=Kind::ChatRoot;
  }
  cache[next++%cache.size()]={vt,result};return result;
 }
 Focus sample(std::uint64_t now) {
  detail="module unavailable";panel=table=0;
  if(!module||!accepted){
   if(now<retryAt)return Focus::Unknown;
   retryAt=now+5000;module=GetModuleHandleW(L"vgui2.dll");
   if(!module)return Focus::Unknown;
   accepted=source_camera::matchesImage(module,1782844837u,0x64000,"FreeCamera vgui2")&&
    verifiedModuleFile(module,"3188733e5cb87a2c72e616160e7c5298da065dcaa3248021f4abd5694eb701c1");
   if(!accepted){detail="unsupported vgui2";return Focus::Unknown;}
   cache={};next=0;
  }
  const auto base=std::uint32_t(std::uintptr_t(module));
  std::uint32_t vt=0,target=0,focus=0;
  std::int32_t ctx=-2;
  // Verify live singleton and original GetFocus slot. Never bypass a hook.
  if(!read(base+InputRva,vt)||vt!=base+InputTable||
     !read(vt+4*4,target)||target!=base+0x3980||
     !read(base+InputRva+0xce8,ctx)){detail="input profile mismatch";return Focus::Unknown;}
  context=static_cast<unsigned>(ctx);
  if(ctx==-1){
   if(!read(base+InputRva+0xc5c,focus)){detail="default focus unreadable";return Focus::Unknown;}
  }else{
   std::uint32_t data=0,capacity=0;
   if(ctx<0||ctx>=256||!read(base+InputRva+0xcec,data)||
      !read(base+InputRva+0xcf0,capacity)||unsigned(ctx)>=capacity||
      !read(std::uint64_t(data)+std::uint64_t(ctx)*0xb40+0xaac,focus)){
    detail="context unavailable";return Focus::Unknown;
   }
  }
  panel=focus;if(!focus){detail="no focus";return Focus::Other;}
  // VPanel +24h IClientPanel pointer (slot39 at RVA 1dd60);
  // +18h parent; +4ah visibility and keyboard permission.
  std::uint32_t client=0;unsigned char flags=0;
  if(!read(focus,vt)||vt!=base+PanelTable||
     !read(std::uint64_t(focus)+0x4a,flags)||
     !read(std::uint64_t(focus)+0x24,client)){
   detail="focus panel unverified";return Focus::Unknown;
  }
  if((flags&0x11)!=0x11){detail="focus hidden or keyboard disabled";return Focus::Other;}
  const auto kind=type(client);
  if(kind==Kind::Unknown){detail="focus RTTI unavailable";return Focus::Unknown;}
  if(kind!=Kind::Text){detail="non-text focus";return Focus::Other;}
  const auto leafTable=table;
  // Chat root may be keyboard-disabled during fade-out even if the leaf
  // still exists. Only check parents on recognized text focus, bounded.
  auto p=focus;
  for(unsigned depth=0;depth<32;++depth){
   std::uint32_t parent=0;
   if(!read(std::uint64_t(p)+0x18,parent)){detail="parent unreadable";return Focus::Unknown;}
   if(!parent){table=leafTable;detail="text focus";return Focus::Text;}
   if(parent==p||!read(parent,vt)||vt!=base+PanelTable||
      !read(std::uint64_t(parent)+0x4a,flags)||
      !read(std::uint64_t(parent)+0x24,client)){
    detail="parent unverified";return Focus::Unknown;
   }
   if(!(flags&1)){detail="hidden ancestor";return Focus::Other;}
   if(type(client)==Kind::ChatRoot&&!(flags&0x10)){detail="chat root keyboard disabled";return Focus::Other;}
   p=parent;
  }
  detail="parent depth limit";return Focus::Unknown;
 }
};
}
