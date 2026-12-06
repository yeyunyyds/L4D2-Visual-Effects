#pragma once
// Verified, read-only 2026 L4D2 client.dll ConVar probe for a verified native
// camera-state indicator. This never calls an unverified engine virtual
// and never writes/redirects game memory. No external camera add-on hooks or dependencies.
#include "view_compat.hpp"
#include "fpb_test_view_policy.hpp"
#include "fpb_native_view_policy.hpp"
#include "native_context.hpp"
#include "module_verification.hpp"
#include "diagnostics.hpp"
#include "dango/source_entities.hpp"
#include <atomic>
#include <optional>
#include <cstdint>
#include <cstring>
#include <cstdio>
namespace visual::viewcompat {
inline std::atomic<std::uintptr_t> acceptedImage{0};
inline std::atomic<Mode> mode{Mode::Unknown};
inline std::atomic<bool> enteringFirst{false};
inline std::atomic<unsigned> generation{1};
inline std::atomic<const char*> status{"View compatibility disabled"};
inline std::atomic<int> shoulderValue{-1};
inline std::atomic<int> horizontalUnits{-1},eyeHeightUnits{-1};
inline TestLatch testLatch{};
inline NativeLatch nativeLatch{};
inline std::atomic<NativeReason> nativeReason{NativeReason::Unknown};
inline std::atomic<bool> guessActionBlocked{false};
inline std::atomic<TestReason> testReason{TestReason::Unverified};
inline std::atomic<int> testAction{-1};
inline std::atomic<bool> shoulderSwitchPending{false};
inline std::atomic<unsigned> shoulderSwitchEdges{0};
inline void publishShoulderSwitch() noexcept {
 shoulderSwitchPending=testLatch.shoulderPending;shoulderSwitchEdges=testLatch.shoulderEdges;
}
inline CameraLatch latch{}; // Game-thread only: never modified from Studio draw.
inline void reset() noexcept {
 latch.reset();testLatch.reset();nativeLatch.reset();publishShoulderSwitch();nativeReason=NativeReason::Unknown;guessActionBlocked=false;testReason=TestReason::Unverified;testAction=-1;enteringFirst=false;
 if(mode.exchange(Mode::Unknown,std::memory_order_acq_rel)!=Mode::Unknown)
  generation.fetch_add(1,std::memory_order_acq_rel);
 status="View mode unverified";
 shoulderValue=-1;horizontalUnits=-1;eyeHeightUnits=-1;
}
inline std::optional<bool> readShoulder() noexcept {
 auto module=source_camera::clientModule;
 if(!module)return std::nullopt;
 auto base=std::uintptr_t(module);
 if(acceptedImage.load(std::memory_order_acquire)!=base){
  if(!source_camera::matchesImage(module,source_camera::ClientTimestamp,
        source_camera::ClientImageSize,"view-mode client")||
     !verifiedModuleFile(module,
        "4d01ed9fb856d57ce549b8587c386f361083ee581b001295fac0eff4c835d52d"))
   return std::nullopt;
  acceptedImage.store(base,std::memory_order_release);
 }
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
                            const std::optional<bool>& shoulder) noexcept {
 dango::CameraPose pose{};
 shoulderValue=shoulder?(*shoulder?1:0):-1;
 Observation evidence{};
 if(camera.active&&dango::cameraPose(camera,pose))
  evidence=classify(pose,origin,shoulder);
 // The actual shoulder camera should remain Third even if the entity origin
 // cannot be read for one frame (but camera validity is still required).
 if(camera.active&&shoulder&&*shoulder)evidence.evidence=Mode::Third;
 horizontalUnits=std::isfinite(evidence.horizontal)?int(evidence.horizontal):-1;
 eyeHeightUnits=std::isfinite(evidence.eyeHeight)?int(evidence.eyeHeight):-1;
 auto previous=mode.load(std::memory_order_acquire);
 auto resolved=latch.update(evidence.evidence,camera.tick,camera.epoch);
 enteringFirst=resolved!=Mode::First&&latch.candidate==Mode::First&&evidence.evidence==Mode::First;
 if(resolved!=previous){
  mode.store(resolved,std::memory_order_release);
  generation.fetch_add(1,std::memory_order_acq_rel);
  if(logging::periodicDebugEnabled()){
   char info[200]{};
   std::snprintf(info,sizeof(info),"FPB_VIEW view=%s sample=%s shoulder=%d xy=%d eyeZ=%d",
    label(resolved),label(evidence.evidence),shoulderValue.load(),horizontalUnits.load(),eyeHeightUnits.load());
   diagnostics::debug(info);
  }
 }
 return resolved;
}
inline void publishTest(Mode resolved) noexcept {
 auto previous=mode.exchange(resolved,std::memory_order_acq_rel);
 enteringFirst=false; // no provisional cosmetics while action return is pending
 auto old=testReason.exchange(testLatch.reason);
 if(previous!=resolved)generation.fetch_add(1,std::memory_order_acq_rel);
 if((previous!=resolved||old!=testLatch.reason)&&logging::periodicDebugEnabled()){
  char line[200]{};std::snprintf(line,sizeof(line),"FPB_TEST view=%s reason=%s action=%d shoulder=%d xy=%d eyeZ=%d",
   label(resolved),testLabel(testLatch.reason),testAction.load(),shoulderValue.load(),horizontalUnits.load(),eyeHeightUnits.load());
  diagnostics::debug(line);
 }
}
inline Mode detectTest(const dango::GameCameraFrame& camera,const std::optional<dango::Vec3>& origin,
                       const std::optional<bool>& shoulder,int action) noexcept {
 dango::CameraPose pose{};Observation geo{};
 const bool valid=camera.active&&origin.has_value()&&dango::cameraPose(camera,pose);
 if(valid)geo=classify(pose,origin,std::nullopt);
 shoulderValue=shoulder?int(*shoulder):-1;testAction=action;
 horizontalUnits=std::isfinite(geo.horizontal)?int(geo.horizontal):-1;
 eyeHeightUnits=std::isfinite(geo.eyeHeight)?int(geo.eyeHeight):-1;
 const auto resolved=testLatch.update(action,shoulderValue.load(),geo,valid,camera.tick,camera.epoch,true);
 publishShoulderSwitch();publishTest(resolved);return resolved;
}
inline Mode detectGuess(const dango::GameCameraFrame& camera,const std::optional<dango::Vec3>& origin,
                        const std::optional<bool>& shoulder,int action) noexcept {
 // Only the known action and its return window change legacy Guess.
 if(action==1||testLatch.returnPending){
  dango::CameraPose pose{};Observation geo{};
  const bool valid=camera.active&&origin.has_value()&&dango::cameraPose(camera,pose);
  if(valid)geo=classify(pose,origin,std::nullopt);
  shoulderValue=shoulder?int(*shoulder):-1;testAction=action;
  horizontalUnits=std::isfinite(geo.horizontal)?int(geo.horizontal):-1;
  eyeHeightUnits=std::isfinite(geo.eyeHeight)?int(geo.eyeHeight):-1;
  const auto m=testLatch.update(action,shoulderValue.load(),geo,valid,camera.tick,camera.epoch);
  guessActionBlocked=testLatch.returnPending;
  latch.reset();
  if(guessActionBlocked.load()){publishTest(m);return m;}
  // The existing return window already provided stable first evidence;
  // seed the legacy latch only if the old classifier also confirms it.
  if(valid&&classify(pose,origin,shoulder).evidence==Mode::First){
   latch.committed=latch.candidate=Mode::First;latch.epoch=camera.epoch;latch.lastTick=camera.tick;
  }
 }
 guessActionBlocked=false;testAction=action;testReason=TestReason::Geometry;
 return detectAndCommit(camera,origin,shoulder);
}
inline void publishNative(Mode resolved) noexcept {
 const auto previous=mode.exchange(resolved,std::memory_order_acq_rel);
 enteringFirst=false;
 const auto old=nativeReason.exchange(nativeLatch.reason);
 if(previous!=resolved||old!=nativeLatch.reason){
  generation.fetch_add(1,std::memory_order_acq_rel);
  if(logging::periodicDebugEnabled()){
   char line[160]{};
   std::snprintf(line,sizeof(line),"FPB_NATIVE view=%s reason=%s action=%d",label(resolved),nativeLabel(nativeLatch.reason),testAction.load());
   diagnostics::debug(line);
  }
 }
}
inline Mode detectNative(const dango::GameCameraFrame& camera,const std::optional<dango::Vec3>& origin,
                         const std::optional<bool>& shoulder,int action,int input,int player,bool rawVeto=false,int nativeMode=-1) noexcept {
 dango::CameraPose pose{};Observation geo{};
 // Native requires a valid camera and verified local identity (caller), not
 // a usable origin. Geometry/origin is required only for Hybrid fallback.
 const bool cameraValid=camera.active&&dango::cameraPose(camera,pose);
 // Verified ordinary local mode bypasses geometric classification and the
 // continuously warmed Hybrid path. Reset fallback evidence so loss of
 // authority cannot reuse a stale first-person decision.
 if(cameraValid&&action==0&&(nativeMode==1||nativeMode==2)){
  ++nativecontext::playerFastFrames;
  shoulderValue=shoulder?int(*shoulder):-1;testAction=action;
  horizontalUnits=-1;eyeHeightUnits=-1;
  testLatch.reset();testLatch.epoch=camera.epoch;testLatch.lastTick=camera.tick;
  testLatch.lastShoulder=shoulderValue.load();testLatch.lastShoulderTick=camera.tick;
  publishShoulderSwitch();testReason=TestReason::Unverified;
  const auto resolved=nativeLatch.update(action,input,player,Mode::Unknown,geo,true,camera.tick,camera.epoch,rawVeto);
  publishNative(resolved);return resolved;
 }
 const bool geoValid=cameraValid&&origin.has_value();
 if(geoValid)geo=classify(pose,origin,std::nullopt);
 shoulderValue=shoulder?int(*shoulder):-1;testAction=action;
 horizontalUnits=std::isfinite(geo.horizontal)?int(geo.horizontal):-1;
 eyeHeightUnits=std::isfinite(geo.eyeHeight)?int(geo.eyeHeight):-1;
 // Keep Hybrid warm without publishing it or disturbing native confirmation.
 const auto hybrid=testLatch.update(action,shoulderValue.load(),geo,geoValid,camera.tick,camera.epoch,true,mode.load()==Mode::First);
 publishShoulderSwitch();testReason=testLatch.reason;
 const auto resolved=nativeLatch.update(action,input,player,hybrid,geo,cameraValid,camera.tick,camera.epoch,rawVeto);
 publishNative(resolved);return resolved;
}
} // namespace visual::viewcompat
