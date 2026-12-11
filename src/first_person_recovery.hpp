#pragma once
#include "first_person_recovery_policy.hpp"
#include "fpb_pose_retry_policy.hpp"
#include "first_person_body_effects.hpp"
namespace visual::firstperson::recovery {
inline Policy policy; // Source game callback only
inline PoseRetry posePolicy;
inline std::uint32_t poseHandle=0xffffffffu;
inline std::uint64_t poseTick=0,posePrevGood=0,posePrevBad=0;
inline std::atomic<unsigned> poseRetries{0},poseExhausted{0};
inline void interruptPose() noexcept {poseTick=0;posePolicy.interrupt();}
inline PoseAction pollPose(const dango::GameCameraFrame& frame) noexcept {
 const auto handle=currentHandle.load();
 if(handle!=poseHandle){poseHandle=handle;posePolicy=PoseRetry{};poseTick=0;}
 if(poseTick&&frame.tick>=poseTick&&frame.tick-poseTick<PoseRetry::WindowMs)return PoseAction::None;
 const auto good=effects::poseGood.load(std::memory_order_relaxed),bad=effects::poseBad.load(std::memory_order_relaxed);
 auto action=PoseAction::None;
 if(poseTick&&frame.tick>=poseTick&&good>=posePrevGood&&bad>=posePrevBad)
  action=posePolicy.sample(frame.tick-poseTick,good-posePrevGood,bad-posePrevBad);
 else posePolicy.interrupt();
 poseTick=frame.tick;posePrevGood=good;posePrevBad=bad;
 return action;
}
inline void beginFrame(std::uint32_t epoch) noexcept {
 if(policy.beginEpoch(epoch)){
  posePolicy=PoseRetry{};poseHandle=0xffffffffu;poseTick=0;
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
 if(policy.suspended){interruptPose();return;}
 const auto cfg=std::atomic_load(&options);
 // Cheap interruption guards even between healthy 1 Hz polls.
 if(!cfg->enabled||!cfg->dynamicAnchor||!cfg->autoRecovery||freeCamera||
    !frame.active||!validatedLocal.load()||!native::active.load()||
    frameDrawPath.load()!=presentation::Path::Full||
    (!compositePolicy(cfg->compatibilityMode)&&probeShoulder.load()!=0)||currentEpoch.load()!=frame.epoch){
  policy.interrupt();interruptPose();return;
 }
 // Only count uninterrupted, confirmed first-person intervals. Do not
 // mistake native views, mixed valid draws or inactivity for a pose fault.
 const bool firstView=viewcompat::mode.load()==viewcompat::Mode::First;
 if(!firstView)interruptPose();
 const bool poseDue=firstView&&(!poseTick||frame.tick<poseTick||frame.tick-poseTick>=PoseRetry::WindowMs||poseHandle!=currentHandle.load());
 const bool recognitionDue=policy.due(frame.tick);
 if(!poseDue&&!recognitionDue)return;
 const bool recognized=bool(effects::activeModel());
 if(!recognized)interruptPose();
 if(recognized&&poseDue){
  const auto poseAction=pollPose(frame);
  if(poseAction==PoseAction::Retry){
   dango::CameraPose pose{};
   auto origin=viewcompat::freshLocalOrigin(localBase.load());
   if(dango::cameraPose(frame,pose)&&viewcompat::classify(pose,origin,std::nullopt).evidence==viewcompat::Mode::First){
    ++poseRetries;source_camera::log("FPB_POSE_RECOVERY retry: continuous invalid full-view poses; requesting existing local reset");
    interruptPose();policy.interrupt();resetLocal();return;
   }
   // No independent near-eye evidence: do not consume the retry.
   posePolicy.attempted=false;interruptPose();
  }else if(poseAction==PoseAction::Exhausted){
   ++poseExhausted;source_camera::log("FPB_POSE_RECOVERY exhausted: keeping original pose on invalid draws");
  }
 }
 if(!recognitionDue)return;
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
