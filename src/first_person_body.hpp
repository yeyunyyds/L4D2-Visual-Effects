#pragma once
#include "native_context.hpp"
// FPB validates local CTerrorPlayer identity then opens the verified native
// DrawModel branch. There is no observational ShouldDraw[3] hook.
#include <atomic>
#include <memory>
#include <cstdint>
#include "first_person_body_config.hpp"
#include "free_camera_body_policy.hpp"
#include "first_person_native_gate.hpp"
#include "first_person_native_visibility.hpp"
#include "first_person_draw_plan.hpp"
#include "view_compat_runtime.hpp"
#include "fpb_native_camera.hpp"
#include "local_player.hpp"
#include "survivors.hpp"
#include "fpb_identity_policy.hpp"
namespace visual::firstperson {
inline std::shared_ptr<const Settings> options=std::make_shared<const Settings>();
inline std::atomic<const char*> status{u8"关闭：原生可见性保持不变"};
inline std::atomic<std::uint32_t> currentHandle{0xffffffffu},currentEpoch{0},localBase{0};
inline std::atomic<std::uint64_t> localTick{0};
inline std::atomic<bool> worldBodyActive{false},validatedLocal{false};
inline std::atomic<const char*> identityStage{"idle"};
inline std::atomic<unsigned> identityMask{0},identityRefreshes{0};
inline constexpr int missingField=-2147483647-1;
inline std::atomic<int> observedModelIndex{missingField},observedTeam{missingField},observedHealth{missingField},observedLife{missingField},observedDormant{missingField};
inline std::atomic<std::uint64_t> candidateTick{0};
inline std::atomic<bool> extendedObservation{false};
struct ExtendedCandidate {std::uint32_t epoch,handle,base;int modelIndex;};
struct ExtendedProof {std::shared_ptr<const ExtendedCandidate> candidate;std::uint64_t tick;};
inline std::shared_ptr<const ExtendedCandidate> extendedCandidate;
inline std::shared_ptr<const ExtendedProof> extendedProof;
inline void forgetExtended() noexcept {
 if(!extendedObservation.exchange(false,std::memory_order_acq_rel))return;
 candidateTick=0;
 std::atomic_store(&extendedCandidate,std::shared_ptr<const ExtendedCandidate>{});
 std::atomic_store(&extendedProof,std::shared_ptr<const ExtendedProof>{});
}
inline bool wantsExtendedObservation() noexcept {return extendedObservation.load(std::memory_order_acquire);}
inline bool extendedReady(std::uint32_t epoch,std::uint32_t handle,std::uint32_t base,int index) noexcept {
 try {
  auto c=std::atomic_load(&extendedCandidate);
  if(!c||c->epoch!=epoch||c->handle!=handle||c->base!=base||c->modelIndex!=index){
   forgetExtended();c=std::make_shared<const ExtendedCandidate>(ExtendedCandidate{epoch,handle,base,index});
   std::atomic_store(&extendedCandidate,c);extendedObservation.store(true,std::memory_order_release);
  }
  const auto now=std::uint64_t(GetTickCount64());candidateTick=now;
  auto proof=std::atomic_load(&extendedProof);
  return proof&&proof->candidate==c&&identitypolicy::recent(now,proof->tick,2000);
 }catch(...){forgetExtended();return false;}
}
inline void clearActorDiagnostic() noexcept {
 identityMask=0;observedModelIndex=observedTeam=observedHealth=observedLife=observedDormant=missingField;
}
inline void retryIdentity(std::uint64_t tick,std::uint32_t epoch) noexcept {
 static std::uint64_t last=0;static std::uint32_t previousEpoch=0;
 if(previousEpoch!=epoch){last=0;previousEpoch=epoch;}
 if(last&&tick>=last&&tick-last<1000)return;
 last=tick;source_entities::requestLocalRefresh();++identityRefreshes;
}
inline freecamerabody::Transition cameraTransition;
// Only the game-thread class lookup publishes offsets. Draw-time code uses
// the identity/serial-validated entity and safe reader, never the class map.
inline std::atomic<int> flagsOffset{-1},originOffset{-1},velocityOffset{-1},probeShoulder{-1},actionOffset{-1};
inline std::atomic<unsigned> cosmeticGeneration{0},recoveryGeneration{0};
// Runtime-only suspension; never serialized as the requested FPB preference.
inline std::atomic<bool> recoverySuspended{false};
inline bool effectiveEnabled() noexcept {return !recoverySuspended.load(std::memory_order_acquire)&&std::atomic_load(&options)->enabled;}
inline std::atomic<CompatibilityMode> frameCompatibility{CompatibilityMode::Off};
inline std::atomic<presentation::Path> frameDrawPath{presentation::Path::Native};
inline void clear(bool keepExtended=false) noexcept{
 if(!keepExtended)forgetExtended();
 frameDrawPath=presentation::Path::Native;
 if(validatedLocal.exchange(false)){viewcompat::reset();++cosmeticGeneration;}
 nativecamera::resetDecision();worldBodyActive=false;currentHandle=0xffffffffu;currentEpoch=0;localBase=0;localTick=0;flagsOffset=-1;originOffset=-1;velocityOffset=-1;probeShoulder=-1;actionOffset=-1;
}
// The action property is resolved from a verified local class schema. Recheck
// the handle serial before a live read outside the post-render validation.
inline int readAction(std::uint32_t entity,int offset) noexcept {
 if(!entity||offset<0||std::uint64_t(entity)+unsigned(offset)+4>0x100000000ull)return -1;
 std::uint32_t word=0;
 if(!source_entities::wire::load(source_entities::reader,entity+unsigned(offset),word)||word>32)return -1;
 return int(word);
}
inline bool testIdentity() noexcept {
 auto base=localBase.load();auto handle=currentHandle.load();auto now=std::uint64_t(GetTickCount64()),tick=localTick.load();
 if(!validatedLocal.load()||!base||handle==0xffffffffu||!source_entities::list||
    currentEpoch.load()!=source_camera::epoch||now<tick||now-tick>250)return false;
 auto entries=std::uint32_t(std::int64_t(std::uintptr_t(source_entities::list))+source_entities::profile::EntryBaseDelta);
 source_entities::wire::Entry e{};
 return source_entities::wire::load(source_entities::reader,entries+(handle&4095u)*sizeof(e),e)&&e.entity==base&&e.serial==(handle>>12);
}
// Pre-render may revoke, never grant a first-person gate. Native positive
// evidence and known actions are tested before the original game render.
// No game calls or patch writes occur inside a Studio draw.
inline void compatibilityPreRender(bool detached) noexcept {
 // With no validated local body there is nothing to revoke.
 if(detached||!validatedLocal.load(std::memory_order_acquire))return;
 const auto cfg=std::atomic_load(&options);
 const auto requested=cfg->compatibilityMode;
 if(!cfg->enabled||recoverySuspended.load(std::memory_order_acquire)||!compatibilityEnabled(requested)||
    frameCompatibility.load()!=requested||!testIdentity())return;
 const auto base=localBase.load(),epoch=currentEpoch.load();
 const auto tick=std::uint64_t(GetTickCount64());
 const int action=readAction(base,actionOffset.load());
 const bool wasFirst=viewcompat::mode.load(std::memory_order_acquire)==viewcompat::Mode::First;
 bool shoulderEdge=false;
 if(compositePolicy(requested)){
  const auto shoulder=viewcompat::readShoulder();
  const int value=shoulder?int(*shoulder):-1;
  shoulderEdge=viewcompat::testLatch.observeShoulder(value,tick,epoch,wasFirst);
  if(shoulderEdge){
   viewcompat::shoulderValue=value;viewcompat::publishShoulderSwitch();
   if(requested==CompatibilityMode::Native)viewcompat::testReason=viewcompat::testLatch.reason;
  }
 }
 bool switchRevoked=false;
 if(requested==CompatibilityMode::Native){
  const auto read=action==1?nativecamera::Decision{}:nativecamera::sample(base);
  if(action==1)nativecamera::resetDecision();
  if(action==1||read.input==1||read.player==1){
   viewcompat::testAction=action;
   if(action==1){viewcompat::testLatch.forceAction(tick,epoch);viewcompat::publishShoulderSwitch();}
   const auto why=action==1?viewcompat::NativeReason::Action:
       read.player==1?viewcompat::NativeReason::Player:viewcompat::NativeReason::Input;
   viewcompat::publishNative(viewcompat::nativeLatch.external(why,tick,epoch));
  }else if(read.rawVeto){
   viewcompat::testAction=action;
   viewcompat::publishNative(viewcompat::nativeLatch.revokeRaw(tick,epoch));
  }else if(viewcompat::shoulderRevokesFallback(shoulderEdge,wasFirst,read.input,read.player)){
   viewcompat::testAction=action;
   viewcompat::publishNative(viewcompat::nativeLatch.revokeFallback());switchRevoked=true;
  }else return;
 }else if(action==1){
  viewcompat::testAction=1;
  const auto m=viewcompat::testLatch.forceAction(tick,epoch);
  if(requested==CompatibilityMode::Guess)viewcompat::guessActionBlocked=true;
  else viewcompat::publishShoulderSwitch();
  viewcompat::publishTest(m);
 }else if(requested==CompatibilityMode::Hybrid&&shoulderEdge&&wasFirst){
  viewcompat::testAction=action;
  viewcompat::publishTest(viewcompat::Mode::Unknown);switchRevoked=true;
 }else return;
 // Revoke the draw plan before attempting the verified restore.
 frameDrawPath=presentation::Path::Native;
 const bool restored=native::disable();
 if(switchRevoked){
  status=restored?u8"视角切换保护：原生门控已恢复":native::state.load();
  if(!restored)source_camera::log("FPB_SHOULDER_SWITCH pre-restore failed");
  else if(logging::periodicDebugEnabled())diagnostics::debug("FPB_SHOULDER_SWITCH pre-restore verified");
 }
}
inline void onFrame(const dango::GameCameraFrame& camera,bool freeCameraRequested,bool forceWorldBody,bool studioAvailable) noexcept {
 // Reset the first-/third-person evidence on BOTH F6 edges. The detached
 // camera's distance is not a valid hint after returning to normal view.
 if(cameraTransition.update(freeCameraRequested)){viewcompat::reset();nativecamera::resetDecision();++cosmeticGeneration;}
 struct RestoreOnFailure {bool succeeded=false;~RestoreOnFailure(){if(!succeeded){frameDrawPath=presentation::Path::Native;native::disable();}}} gate;

 if(!effectiveEnabled()&&!forceWorldBody){
  identityStage="disabled";clearActorDiagnostic();
  clear();status=recoverySuspended.load()?u8"本图自动暂停：下次进图恢复":u8"关闭：原生可见性保持不变";return;
 }
 if(!freeCameraRequested&&!studioAvailable){
  identityStage="studio-unavailable";clearActorDiagnostic();
  clear();status=u8"等待 Studio 绘制接口，身体效果暂不可用";return;
 }
 if(!camera.active||!source_camera::hooked){
  identityStage="camera-unavailable";clearActorDiagnostic();
  clear();status=u8"等待有效游戏相机";return;
 }
 auto frame=std::atomic_load(&source_entities::localSnapshot);
 if(!source_entities::bound||source_entities::faulted||frame->epoch!=camera.epoch||
    camera.tick<frame->tick||camera.tick-frame->tick>250){
  identityStage="snapshot-unavailable";clearActorDiagnostic();
  if(source_entities::bound&&!source_entities::faulted)retryIdentity(camera.tick,camera.epoch);
  clear();status=u8"实体快照未验证或过期";return;
 }
 auto handle=visual::localplayer::handleAtIndex(*frame,int(source_entities::localRequestedIndex));
 if(handle==0xffffffffu){
  identityStage="local-handle-unavailable";identityMask=identitypolicy::NoRecord;
  observedModelIndex=observedTeam=observedHealth=observedLife=observedDormant=missingField;
  if(source_entities::localRequestedIndex)retryIdentity(camera.tick,camera.epoch);
  clear();status=u8"本机身份/引擎 ABI 未通过";return;
 }
 const source_entities::Record* actor=nullptr;
 for(const auto& r:frame->records)if(r.handle==handle){actor=&r;break;}
 const auto team=actor?actor->team:std::optional<int>{};
 const auto health=actor?actor->health:std::optional<int>{};
 const auto life=actor?actor->lifeState:std::optional<std::uint8_t>{};
 const auto dormant=actor?actor->dormant:std::optional<bool>{};
 const auto model=actor?actor->modelIndex:std::optional<int>{};
 observedTeam=team.value_or(missingField);observedHealth=health.value_or(missingField);
 observedLife=life?int(*life):missingField;observedDormant=dormant?int(*dormant):missingField;
 observedModelIndex=model.value_or(missingField);
 const auto mask=identitypolicy::actor(actor!=nullptr,actor&&actor->className=="CTerrorPlayer",team,health,life,dormant);
 const auto kind=identitypolicy::model(model);
 identityMask=mask;
 if(mask||kind==identitypolicy::Model::Missing||kind==identitypolicy::Model::Invalid){
  identityStage=mask?"actor-rejected":kind==identitypolicy::Model::Missing?"model-field-missing":"model-index-invalid";
  if(identitypolicy::incomplete(mask,kind)||(!mask&&kind==identitypolicy::Model::Invalid))retryIdentity(camera.tick,camera.epoch);
  clear();status=u8"本机身份或模型数据未通过：请查看运行诊断";return;
 }
 auto index=handle&4095u;
 auto object=std::uint32_t(std::uintptr_t(source_entities::list));
 auto entries=std::uint32_t(std::int64_t(object)+source_entities::profile::EntryBaseDelta);
 source_entities::wire::Entry entry{};
 if(!source_entities::wire::load(source_entities::reader,entries+index*sizeof(entry),entry)||
    !entry.entity||entry.serial!=(handle>>12)){
  identityStage="serial-rejected";clear();status=u8"实体 handle/serial 未通过";return;
 }
 if(kind==identitypolicy::Model::ExtendedCandidate){
  if(!identitypolicy::ready(kind,extendedReady(camera.epoch,handle,entry.entity,*model))){
   identityStage="extended-awaiting-native-model";
   clear(true);status=u8"扩展模型索引：等待原生绘制证据";return;
  }
 }else forgetExtended();
 identityStage=kind==identitypolicy::Model::ExtendedCandidate?"extended-verified":"ordinary-verified";
 // FreeCamera moves only the camera. The verified local player remains a
 // real networked CTerrorPlayer at its original position. Do not classify
 // detached camera distance as third-person view.
 if(currentHandle.load()!=handle||currentEpoch.load()!=camera.epoch){viewcompat::reset();++cosmeticGeneration;}
 const auto cfg=std::atomic_load(&options);
 if(frameCompatibility.load()!=cfg->compatibilityMode){
  viewcompat::reset();nativecamera::resetDecision();++cosmeticGeneration;frameCompatibility.store(cfg->compatibilityMode);
 }
 const bool compat=compatibilityEnabled(cfg->compatibilityMode);
 // Cache offsets only across the same game-thread schema generation and class.
 static std::uint64_t schemaGeneration=~std::uint64_t{0};
 static int schemaClass=-1,cachedFlags=-1,cachedOrigin=-1,cachedVelocity=-1,cachedAction=-1;
 if(schemaGeneration!=source_entities::classSchemaGeneration||schemaClass!=actor->classId||cachedOrigin<0){
 schemaGeneration=source_entities::classSchemaGeneration;schemaClass=actor->classId;
 cachedFlags=cachedOrigin=cachedVelocity=cachedAction=-1;
 for(const auto& pair:source_entities::classes)if(pair.second.name=="CTerrorPlayer"&&pair.second.id==actor->classId&&pair.second.schema){
  const auto& fields=pair.second.fields;
  auto flags=fields.find("m_fFlags"),origin=fields.find("m_vecOrigin");
  auto action=fields.find("m_iCurrentUseAction");
  // Verified on the uploaded client build: the action accessor reads a
  // full DWORD at +0x1ba8. Reject mismatched storage instead of guessing.
  if(action!=fields.end()&&action->second.type==0&&action->second.offset==0x1ba8u)cachedAction=int(action->second.offset);
  auto velocity=fields.find("m_vecVelocity[0]");
  if(velocity==fields.end()||velocity->second.type!=2)velocity=fields.find("m_vecVelocity");
  if(velocity!=fields.end()&&velocity->second.type==2&&velocity->second.offset<=65524u)cachedVelocity=int(velocity->second.offset);
  if(flags!=fields.end()&&flags->second.type==0&&flags->second.offset<=65532u)cachedFlags=int(flags->second.offset);
  if(origin!=fields.end()&&origin->second.type==2&&origin->second.offset<=65524u)cachedOrigin=int(origin->second.offset);
  break;
 }
 }
 flagsOffset=cachedFlags;originOffset=cachedOrigin;velocityOffset=cachedVelocity;actionOffset=cachedAction;
 const auto actualShoulder=viewcompat::readShoulder();probeShoulder=actualShoulder?(*actualShoulder?1:0):-1;
 // Avoid GCC's maybe-uninitialized optional temporary on the x86 build.
 const auto bodyMode=!freeCameraRequested?freecamerabody::Mode::NormalView:
    (compat&&!compositePolicy(cfg->compatibilityMode)&&actualShoulder.value_or(false)?
       freecamerabody::Mode::NativeThirdPerson:freecamerabody::Mode::WorldAnchored);
 if(bodyMode!=freecamerabody::Mode::NormalView){
  viewcompat::shoulderValue=compat?probeShoulder.load():-1;
  viewcompat::horizontalUnits=-1;viewcompat::eyeHeightUnits=-1;
  if(bodyMode==freecamerabody::Mode::NativeThirdPerson){
   // An actual native third-person camera already controls local player
   // visibility. Do not force an extra first-person DrawModel branch.
   viewcompat::status="FreeCamera: native third-person drawing preserved";
   clear();status=u8"FreeCamera：原生第三人称绘制";return;
  }
  viewcompat::status="FreeCamera: world-anchored local player, no camera distance test";
 }else if(compat){
  // Normal game view retains all existing compatibility behavior.
  std::optional<dango::Vec3> origin;
  dango::Vec3 v{};
  if(cachedOrigin>=0&&std::uint64_t(entry.entity)+unsigned(cachedOrigin)+sizeof(v)<=0x100000000ull&&
     source_entities::wire::load(source_entities::reader,entry.entity+unsigned(cachedOrigin),v)&&
     std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z)&&
     std::max({std::abs(v.x),std::abs(v.y),std::abs(v.z)})<=1000000.f)origin=v;
  if(!origin && frame->tick+75>=camera.tick)origin=actor->networkOrigin;
  const int action=readAction(entry.entity,cachedAction);
  viewcompat::Mode viewed=viewcompat::Mode::Unknown;
  if(cfg->compatibilityMode==CompatibilityMode::Native){
   const auto read=action==1?nativecamera::Decision{}:nativecamera::sample(entry.entity);
   if(action==1)nativecamera::resetDecision();
   // Keep the RC5-tested Native/Hybrid fallback; no experimental bypass.
   viewed=viewcompat::detectNative(camera,origin,actualShoulder,action,read.input,read.player,read.rawVeto);
  }else if(cfg->compatibilityMode==CompatibilityMode::Hybrid)
   viewed=viewcompat::detectTest(camera,origin,actualShoulder,action);
  else viewed=viewcompat::detectGuess(camera,origin,actualShoulder,action);
  viewcompat::status=viewed==viewcompat::Mode::First?"第一人称：身体显示已启用":
      viewed==viewcompat::Mode::Third?(cfg->compatibilityMode==CompatibilityMode::Guess&&!viewcompat::guessActionBlocked.load()?
        "第三人称：原生门控持续放行，不修改模型":"第三人称：恢复原生绘制"):
      (cfg->compatibilityMode==CompatibilityMode::Guess&&!viewcompat::guessActionBlocked.load()?
        "视角状态不明确：原生门控持续放行，不修改模型":"视角状态不明确：等待确认");
 }else if(viewcompat::mode.load(std::memory_order_acquire)!=viewcompat::Mode::Unknown){
  viewcompat::reset();viewcompat::status="视角兼容已关闭";
 }
 currentHandle=handle;currentEpoch=camera.epoch;localBase=entry.entity;localTick=camera.tick;
 validatedLocal=true;
 // The one-byte patch previously stayed active through third-person views,
 // even when the Studio cosmetic gate refused to alter the bones. That
 // exposed local model draws which should remain owned by native rendering.
 // Do this only on the post-render game callback, never from a Studio draw.
 if(!visibility::allowNativeGate(bodyMode,cfg->compatibilityMode,
       viewcompat::mode.load(std::memory_order_acquire),probeShoulder.load(),viewcompat::guessActionBlocked.load())){
  worldBodyActive=false;
  if(native::disable()){
   gate.succeeded=true;
   frameDrawPath=bodyMode==freecamerabody::Mode::NormalView&&effectiveEnabled()?presentation::choose(cfg->compatibilityMode,viewcompat::mode.load(),viewcompat::enteringFirst.load(),probeShoulder.load(),false):presentation::Path::Native;
   status=compat?
     u8"视角未确认为第一人称：原生 DrawModel 门控已恢复":
     u8"明确第三人称：原生 DrawModel 门控已恢复";
  }else status=native::state.load();
  return;
 }
 if(!native::enable(entry.entity)){worldBodyActive=false;status=native::state.load();return;}
 worldBodyActive=bodyMode==freecamerabody::Mode::WorldAnchored;
 gate.succeeded=true;
 frameDrawPath=bodyMode==freecamerabody::Mode::NormalView&&effectiveEnabled()?presentation::choose(cfg->compatibilityMode,viewcompat::mode.load(),viewcompat::enteringFirst.load(),probeShoulder.load(),true):presentation::Path::Native;
 status=worldBodyActive.load()?u8"FreeCamera：本机模型保留世界原位（原生骨骼）":
                              u8"本机原生 DrawModel 分支已放行";
}
inline void stop() noexcept {
 const bool restored=native::disable();clear();viewcompat::reset();cameraTransition.reset();
  status=restored&&native::restoredVerified.load()?
     u8"插件退出：原生 DrawModel 字节已恢复":
     u8"插件退出：DrawModel 恢复未确认，请完全退出游戏";
}
inline bool isDrawing() noexcept {return false;}
}
