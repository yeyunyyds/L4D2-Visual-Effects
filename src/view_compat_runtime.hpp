#pragma once
// SHA-verified native CInput view query; shoulder is configuration/legacy fallback.
// Query only on the game frame callback; never write camera state.
#include "view_compat.hpp"
#include "module_verification.hpp"
#include "dango/source_entities.hpp"
#include <atomic>
#include <optional>
#include <cstdint>
#include <cstring>
#include <cstdio>
namespace visual::viewcompat {
inline std::atomic<std::uintptr_t> acceptedImage{0};
inline std::atomic<Mode> mode{Mode::Unknown};
inline std::atomic<unsigned> generation{1};
inline std::atomic<const char*> status{"View compatibility disabled"};
inline std::atomic<int> shoulderValue{-1}, nativeThirdValue{-1}, effectiveThirdValue{-1};
inline std::atomic<int> horizontalUnits{-1},eyeHeightUnits{-1};
inline CameraLatch latch{}; // Game-thread only: never modified from Studio draw.
inline void reset() noexcept {
 latch.reset();
 if(mode.exchange(Mode::Unknown,std::memory_order_acq_rel)!=Mode::Unknown)
  generation.fetch_add(1,std::memory_order_acq_rel);
 status="View mode unverified";
 shoulderValue=-1;nativeThirdValue=-1;effectiveThirdValue=-1;horizontalUnits=-1;eyeHeightUnits=-1;
}
inline bool verifyClient() noexcept {
 auto module=source_camera::clientModule;
 if(!module)return false;
 auto base=std::uintptr_t(module);
 if(acceptedImage.load(std::memory_order_acquire)!=base){
  if(!source_camera::matchesImage(module,source_camera::ClientTimestamp,
        source_camera::ClientImageSize,"view-mode client")||
     !verifiedModuleFile(module,
        "4d01ed9fb856d57ce549b8587c386f361083ee581b001295fac0eff4c835d52d"))
   return false;
  acceptedImage.store(base,std::memory_order_release);
 }
 return true;
}
inline std::optional<bool> readNativeThirdPerson() noexcept {
 // Report transitions only, including the exact reason for legacy fallback.
 // Game-thread only; never call an unexpected virtual target.
 static int previous=-99;
 std::uint32_t input=0,table=0,query=0;
 const auto base=std::uintptr_t(source_camera::clientModule);
 auto finish=[&](int code,const char* reason)->std::optional<bool>{
  if(previous!=code){
   previous=code;
   char line[256]{};
   std::snprintf(line,sizeof(line),"FPB_NATIVE_VIEW status=%s result=%d input=0x%08x tableRva=0x%08x queryRva=0x%08x",
    reason,code>=0?code:-1,unsigned(input),table?unsigned(table-base):0u,query?unsigned(query-base):0u);
   source_camera::log(line);
  }
  if(code<0)return std::nullopt;
  return code!=0;
 };
 if(!verifyClient())return finish(-2,"client-profile");
 auto& reader=source_entities::reader;
 // Actual CCSInput singleton: client+0x50d5f0 constructs client+0x7b23d0,
 // then +0x50d5ff installs CCSInput vtable +0x5a3b7c (NOT the CInput
 // base construction table +0x575764). Its slot 30 is +0x12e0c0.
 // -1 resolves the active split-screen slot and preserves native semantics.
 if(!reader.read(std::uint32_t(base+0x6e2f04),&input,4)||!input)
  return finish(-3,"input-pointer");
 if(!reader.read(input,&table,4)||table!=base+0x5a3b7c)
  return finish(-4,"CCSInput-vtable");
 if(!reader.read(table+30*4,&query,4)||query!=base+0x12e0c0||
    !source_camera::executable(reinterpret_cast<void*>(std::uintptr_t(query))))
  return finish(-5,"query-target");
 constexpr unsigned char expected[]={0x55,0x8b,0xec,0x56,0x8b,0xf1,0xe8,0x45,0xe6,0x14,0x00};
 unsigned char actual[sizeof(expected)]{};
 if(!reader.read(query,actual,sizeof(actual))||std::memcmp(actual,expected,sizeof(expected)))
  return finish(-6,"query-entry");
 const int value=reinterpret_cast<int(__thiscall*)(void*,int)>(std::uintptr_t(query))(reinterpret_cast<void*>(std::uintptr_t(input)),-1);
 if(value!=0&&value!=1)return finish(-7,"query-result");
 return finish(value,value?"native-third":"native-first");
}
inline std::optional<bool> readShoulder() noexcept {
 if(!verifyClient())return std::nullopt;
 const auto module=source_camera::clientModule;
 const auto base=std::uintptr_t(module);
 // Confirmed against the provided, SHA-verified 2026 client.dll:
 // client+0x500710 registers ConVar("c_thirdpersonshoulder") at +0x7589c8;
 // the ConVar's name, parent and cached integer occupy +0x0c,+0x1c,+0x30.
 constexpr std::uintptr_t kConVarRva=0x7589c8;
 const auto location=std::uint32_t(base+kConVarRva);
 std::uint32_t name=0,parent=0;
 if(!source_entities::reader.read(location+0x0c,&name,4)||
    !source_entities::reader.read(location+0x1c,&parent,4)||
    !source_camera::owns(reinterpret_cast<void*>(std::uintptr_t(name)),module)||
    !source_camera::owns(reinterpret_cast<void*>(std::uintptr_t(parent)),module))return std::nullopt;
 constexpr char expected[]="c_thirdpersonshoulder";
 char text[sizeof(expected)]{};
 if(!source_entities::reader.read(name,text,sizeof(text))||
    std::memcmp(text,expected,sizeof(expected)))return std::nullopt;
 std::int32_t value=-1;
 if(!source_entities::reader.read(parent+0x30,&value,4)||
    (value!=0&&value!=1))return std::nullopt;
 return value==1;
}
// Refresh the player's verified m_vecOrigin directly from the live entity.
// The inventory snapshot is captured only once per 200ms and is too old for
// a movement-sensitive camera comparison. This reads a previously verified
// recvprop; it does not dispatch new engine virtual methods.
inline std::optional<dango::Vec3> freshLocalOrigin(std::uint32_t entity) noexcept {
 if(!entity)return std::nullopt;
 for(const auto& pair:source_entities::classes){
  if(pair.second.name=="CTerrorPlayer"){
   return source_entities::vectorField(entity,pair.second,"m_vecOrigin");
  }
 }
 return std::nullopt;
}
// Only called from firstperson::onFrame after the local player is verified.
// Draw-time code reads the committed mode but does not update it.
inline Mode detectAndCommit(const dango::GameCameraFrame& camera,
                            const std::optional<dango::Vec3>& origin,
                            const std::optional<bool>& effective) noexcept {
 dango::CameraPose pose{};
 Observation evidence{};
 if(camera.active&&dango::cameraPose(camera,pose))
  evidence=classify(pose,origin,effective);
 // The actual shoulder camera should remain Third even if the entity origin
 // cannot be read for one frame (but camera validity is still required).
 if(camera.active&&effective&&*effective)evidence.evidence=Mode::Third;
 horizontalUnits=std::isfinite(evidence.horizontal)?int(evidence.horizontal):-1;
 eyeHeightUnits=std::isfinite(evidence.eyeHeight)?int(evidence.eyeHeight):-1;
 auto previous=mode.load(std::memory_order_acquire);
 auto resolved=latch.update(evidence.evidence,camera.tick,camera.epoch);
 if(resolved!=previous){
  mode.store(resolved,std::memory_order_release);
  generation.fetch_add(1,std::memory_order_acq_rel);
  char info[256]{};
  std::snprintf(info,sizeof(info),"FPB view committed: %s (sample=%s shoulder=%d nativeThird=%d effectiveThird=%d xy=%d eyeZ=%d)",
   label(resolved),label(evidence.evidence),shoulderValue.load(),nativeThirdValue.load(),effectiveThirdValue.load(),
   horizontalUnits.load(),eyeHeightUnits.load());
  source_camera::log(info);
 }
 return resolved;
}
} // namespace visual::viewcompat
