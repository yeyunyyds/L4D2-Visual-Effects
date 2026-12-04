#pragma once
#include "first_person_recovery_policy.hpp"
#include "first_person_body_effects.hpp"
namespace visual::firstperson::recovery {
inline Policy policy; // Source game callback only
inline void beginFrame(std::uint32_t epoch) noexcept {
 if(policy.beginEpoch(epoch)){
  if(recoverySuspended.exchange(false,std::memory_order_acq_rel))
   source_camera::log("FPB_RECOVERY map changed: runtime suspension cleared");
 }
}
inline void resetLocal() noexcept {
 // Invalidate render-side identity and request thread-local cache refresh
 // on that thread's next eligible draw. Never touch shared render hooks.
 ++recoveryGeneration;++cosmeticGeneration;
 effects::modelSeenAt=0;
 std::atomic_store(&effects::modelIdentity,std::shared_ptr<const effects::ModelIdentity>{});
 clear();viewcompat::reset();cameraTransition.reset();
 const bool restored=native::disable();
 status=restored?u8"自动恢复：已深度重置，等待本机模型":native::state.load();
 source_camera::log(restored?"FPB_RECOVERY reset: native gate restored, local identity/cache invalidated":
  "FPB_RECOVERY reset: native restore not verified; existing gate safety rules retained");
}
inline void afterFrame(const dango::GameCameraFrame& frame,bool freeCamera) {
 if(policy.suspended)return;
 const auto cfg=std::atomic_load(&options);
 // Cheap interruption guards even between healthy 1 Hz polls.
 if(!cfg->enabled||!cfg->dynamicAnchor||!cfg->autoRecovery||freeCamera||
    !frame.active||!validatedLocal.load()||!native::active.load()||
    (cfg->compatibilityMode==CompatibilityMode::Test?
      frameDrawPath.load()!=presentation::Path::Full:probeShoulder.load()!=0)||currentEpoch.load()!=frame.epoch){
  policy.interrupt();return;
 }
 if(!policy.due(frame.tick))return;
 const bool recognized=bool(effects::activeModel());
 bool first=false;
 if(!recognized){
  // Only suspect draws pay for independent geometry; do not commit a mode
  // or change the compatibility policy. Require conservative near-eye XY.
  dango::CameraPose pose{};
  auto origin=viewcompat::freshLocalOrigin(localBase.load());
  first=dango::cameraPose(frame,pose)&&
    viewcompat::classify(pose,origin,std::nullopt).evidence==viewcompat::Mode::First;
 }
 const auto action=policy.sample(frame.tick,recognized,first);
 if(action==Action::Reset){resetLocal();return;}
 if(action==Action::Suspend){
  recoverySuspended.store(true,std::memory_order_release);
  clear();viewcompat::reset();++cosmeticGeneration;
  const bool restored=native::disable();
  status=restored?u8"本图自动暂停：下次进图恢复":native::state.load();
  source_camera::log(restored?"FPB_RECOVERY suspended for current map: second recognition timeout":
    "FPB_RECOVERY suspended: native restore not verified; existing gate safety rules retained");
 }
}
}
