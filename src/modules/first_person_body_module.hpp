#pragma once
#include "../module_host.hpp"
#include "../ui_services.hpp"
#include "../first_person_body_effects.hpp"
#include "../first_person_recovery.hpp"
#include "../free_camera_runtime.hpp"
#include "../diagnostics.hpp"
#include "../source_render.hpp"
#include <cstdio>
#include <optional>
#include <string>
#include <atomic>
#include <memory>
#include <utility>

namespace visual::firstpersonfeature {
using namespace visual::ui;
inline std::string value(float number){char buffer[32]{};std::snprintf(buffer,sizeof(buffer),"%.1f",double(number));return buffer;}
inline void note(const std::string& line){diagnostics::write(line);}
inline std::string identityReasons(unsigned mask){
 using namespace firstperson::identitypolicy;
 std::string out;
 auto add=[&](unsigned bit,const char* name){if(mask&bit){if(!out.empty())out+=",";out+=name;}};
 add(NoRecord,"no-record");add(WrongClass,"wrong-class");add(TeamMissing,"team-missing");
 add(WrongTeam,"wrong-team");add(HealthMissing,"health-missing");add(Dead,"dead");
 add(LifeMissing,"life-missing");add(NotAlive,"not-alive");add(Dormant,"dormant");
 return out.empty()?"none":out;
}
inline std::string identityValue(int v){return v==firstperson::missingField?"missing":std::to_string(v);}
inline std::optional<std::string> page(std::uintptr_t id){
 if(id!=860&&id!=863&&id!=864&&id!=865)return std::nullopt;
if(id==860){auto s=std::atomic_load(&visual::firstperson::options);return "\"第一人称身体 · 设置\" {"+
  item(s->enabled?(firstperson::recoverySuspended.load()?u8"身体渲染：[本图暂停]":u8"身体渲染：[开]"):u8"身体渲染：[关]",861)+
  row(firstperson::status.load())+
  item(firstperson::compatibilityMenuLabel(s->compatibilityMode),886)+
  item(s->hideHead?u8"头部骨骼隐藏：[开]":u8"头部骨骼隐藏：[关]",884)+
  item(s->hideArms?u8"第三人称手臂隐藏：[开]":u8"第三人称手臂隐藏：[关]",885)+
  item(s->dynamicAnchor?u8"动态身体定位 [开] · 校准":u8"动态身体定位 [关] · 校准",865)+
  item(u8"模型位置 · 前后/左右/高度",863)+
  item(u8"运行状态与诊断",864)+item(u8"保存设置",101)+"}";}
 if(id==865){auto s=std::atomic_load(&visual::firstperson::options);
  auto model=visual::firstperson::effects::activeModel();
  std::string modelName=model?model->name:std::string(u8"尚未识别本机MOD");
  if(modelName.size()>54)modelName=modelName.substr(modelName.size()-54);
  auto p=model?visual::firstperson::profile(*s,model->name,model->checksum):nullptr;
  std::string saved=p?u8"本MOD校准已保存":u8"本MOD没有单独校准";
  return "\"第一人称身体 · 动态锚点\" {"+
   item(s->dynamicAnchor?u8"动态身体定位：[开]":u8"动态身体定位：[关]",887)+
   item(s->autoRecovery?u8"定位异常自动恢复：[开]":u8"定位异常自动恢复：[关]",897)+
   row(firstperson::recoverySuspended.load()?u8"自动恢复：本图已暂停，下次进图恢复":u8"自动恢复：未识别或持续姿态异常时尝试恢复")+
   item(s->followCameraYaw?u8"胸肩朝向跟随视角：[开]":u8"胸肩朝向跟随视角：[关]",888)+
   row(u8"本机 MOD："+modelName)+row(saved)+
   row(u8"眼位失效回退高度："+value(s->fallbackEyeHeight))+
   item(u8"回退高度 +1",889)+item(u8"回退高度 -1",890)+
   row(u8"手动朝向补偿："+value(s->yawTrim)+u8" 度")+
   item(u8"朝向 +5 度",891)+item(u8"朝向 -5 度",892)+
   item(u8"绑定当前XYZ和朝向到本MOD",894)+
   item(u8"重置当前MOD独立校准",895)+item(u8"保存设置",101)+"}";
 }
 if(id==863){auto s=std::atomic_load(&visual::firstperson::options);
  return "\"第一人称身体 · 模型位置\" {"+
  row(u8"当前前后/左右/高度："+value(s->forward)+" / "+value(s->right)+" / "+value(s->up))+
  item(u8"前移 +"+value(s->step),876)+item(u8"后移 -"+value(s->step),877)+
  item(u8"右移 +"+value(s->step),878)+item(u8"左移 -"+value(s->step),879)+
  item(u8"抬高 +"+value(s->step),880)+item(u8"降低 -"+value(s->step),881)+
  item(u8"调节步长："+value(s->step),882)+item(u8"重置模型位置",883)+item(u8"保存设置",101)+"}";}
 if(id==864){auto s=std::atomic_load(&visual::firstperson::options);
  return "\"第一人称身体 · 运行诊断\" {"+
  row(visual::firstperson::status.load())+
  row(std::string("Identity: ")+firstperson::identityStage.load()+" reasons="+identityReasons(firstperson::identityMask.load())+" model="+identityValue(firstperson::observedModelIndex.load()))+
  row(std::string("View: ")+visual::viewcompat::status.load()+
      " shoulder="+std::to_string(visual::viewcompat::shoulderValue.load())+
      " xy="+std::to_string(visual::viewcompat::horizontalUnits.load())+
      " eyeZ="+std::to_string(visual::viewcompat::eyeHeightUnits.load()))+
  row("FreeCamera world-anchored body: "+std::to_string(visual::firstperson::worldBodyActive.load()))+
  row("Native gate active/enables/restores/failures: "+std::to_string(visual::firstperson::native::active.load())+"/"+std::to_string(visual::firstperson::native::enables.load())+"/"+std::to_string(visual::firstperson::native::restores.load())+"/"+std::to_string(visual::firstperson::native::failures.load()))+
  row("Native gate phase: "+std::string(visual::firstperson::gatepolicy::label(visual::firstperson::native::phase.load())))+
  row("Native gate restoration verified: "+std::to_string(visual::firstperson::native::restoredVerified.load()))+
  row(std::string("Native gate detail: ")+visual::firstperson::native::state.load())+
  row("Native context: "+visual::nativecontext::report())+
  row("Body Studio matches/shifts/rejects: "+std::to_string(visual::firstperson::effects::matched.load())+"/"+std::to_string(visual::firstperson::effects::shifted.load())+"/"+std::to_string(visual::firstperson::effects::shiftRejected.load()))+
  row("Head branch applied/rejected: "+std::to_string(visual::firstperson::effects::headHidden.load())+"/"+std::to_string(visual::firstperson::effects::headRejected.load()))+
  row("Arm branch applied/rejected: "+std::to_string(visual::firstperson::effects::armsHidden.load())+"/"+std::to_string(visual::firstperson::effects::armsRejected.load()))+
  row("Dynamic applied/rejected: "+std::to_string(visual::firstperson::effects::dynamicApplied.load())+"/"+std::to_string(visual::firstperson::effects::dynamicRejected.load()))+
  row("Live camera success/failure: "+std::to_string(visual::firstperson::effects::sameFrameCamera.load())+"/"+std::to_string(visual::firstperson::effects::liveCameraRejected.load()))+
  row("Camera gap accepted/denied, dynamic retained: "+std::to_string(visual::firstperson::effects::cameraGraceApplied.load())+"/"+std::to_string(visual::firstperson::effects::cameraGraceDenied.load())+"/"+std::to_string(visual::firstperson::effects::dynamicGraceApplied.load()))+
  row("Secondary off-axis passes bypassed: "+std::to_string(visual::firstperson::effects::secondaryPassBypassed.load()))+
  row("Shadow-depth draws with native pose: "+std::to_string(visual::firstperson::effects::shadowDepthOriginal.load()))+
  row(std::string(u8"模型：")+visual::firstperson::effects::modelStatus.load())+
  row(std::string(u8"姿态：")+visual::firstperson::effects::poseStatus.load())+
  row(std::string("Pose last failure: ")+firstperson::effects::poseLastFailure.load()+" bone="+std::to_string(firstperson::effects::poseLastBadBone.load()))+
  row("Pose retries/exhausted: "+std::to_string(firstperson::recovery::poseRetries.load())+"/"+std::to_string(firstperson::recovery::poseExhausted.load()))+
  row(visual::firstperson::effects::dynamicStatus.load())+row(visual::firstperson::effects::dynamicSource.load())+
  row(visual::firstperson::effects::headStatus.load())+row(visual::firstperson::effects::armStatus.load())+
  row(visual::firstperson::effects::offsetStatus.load())+
  row(u8"模型MOD与游戏版本的兼容性取决于实际环境")+"}";}

 return std::nullopt;
}
inline bool action(std::uintptr_t id){
 if(id==894||id==895){
  auto model=visual::firstperson::effects::activeModel();
  if(!model){saveMessage=u8"未识别到当前本机MOD；先进入游戏";return true;}
  auto s=*std::atomic_load(&visual::firstperson::options);
  bool ok=id==894?visual::firstperson::storeForModel(s,model->name,model->checksum):
                 visual::firstperson::eraseForModel(s,model->name,model->checksum);
  if(ok){
   std::atomic_store(&visual::firstperson::options,
     std::make_shared<const visual::firstperson::Settings>(std::move(s)));
   saveMessage=id==894?u8"当前XYZ与朝向校准已绑定到本MOD；请再点保存设置":
                       u8"已重置当前MOD的独立校准；请再点保存设置";
  }else saveMessage=u8"没有可更新的当前MOD校准";
  return true;
 }
 if((id>=876&&id<=893)||id==897){
  auto s=*std::atomic_load(&visual::firstperson::options);
  if(visual::firstperson::adjust(s,id)){
   std::atomic_store(&visual::firstperson::options,std::make_shared<const visual::firstperson::Settings>(s));
   if(id==886||id==887){
    ++firstperson::cosmeticGeneration;
    note(id==886?std::string("FPB_COMPAT ")+firstperson::compatibilityLabel(s.compatibilityMode):
        (s.dynamicAnchor?"FPB_DYNAMIC ON":"FPB_DYNAMIC OFF"));
   }
   saveMessage=u8"第一人称身体设置已更新，尚未保存";
   return true;
  }
 }
 if(id==861){auto s=*std::atomic_load(&visual::firstperson::options);s.enabled=!s.enabled;
  std::atomic_store(&visual::firstperson::options,std::make_shared<const visual::firstperson::Settings>(s));
  ++firstperson::cosmeticGeneration;
  if(!s.enabled)firstperson::frameDrawPath=firstperson::presentation::Path::Native;
  const bool restored=firstperson::native::restoredVerified.load();
  saveMessage=s.enabled?(firstperson::recoverySuspended.load()?u8"已保留开启设置，本图暂停直至下次进图":u8"第一人称身体已请求开启，正在验证本机玩家"):
    restored?u8"第一人称身体已关闭，原生绘制状态已恢复":
    u8"身体功能已关闭；将在游戏帧安全阶段协调原生绘制权限";
  note(s.enabled?"FirstPersonBody menu toggle: ON requested":"FirstPersonBody menu toggle: OFF requested");return true;
 }
 return false;
}
inline void drawStudio(const void* info,Matrix3x4* bones,const dango::Vec3& origin,
                  int studioFlags,void* context,modules::StudioNext next){
  // No model metadata, pointer reads or pose processing while FPB is off.
  if(!firstperson::effectiveEnabled()||
     firstperson::frameDrawPath.load(std::memory_order_acquire)==firstperson::presentation::Path::Native){
   next(context,bones,origin);return;
  }
  if(firstperson::freecamerabody::passOriginalStudio(
        freecamera::enabled())){
   // Scheme A: do not move, rotate or hide the native player skeleton to
   // match the detached camera. Keep the model at its true game-world pose.
   next(context,bones,origin);return;
  }
  firstperson::effects::draw(info,bones,origin,studioFlags,[&](Matrix3x4* transformed,const dango::Vec3& adjusted){
   next(context,transformed,adjusted);
  });
 }
inline modules::Module create(){
 modules::Module m;m.id="first-person-body";m.menuOrder=1;
 m.rootItem=[]{
  return item(std::atomic_load(&firstperson::options)->enabled?
   (firstperson::recoverySuspended.load()?u8"第一人称身体 [本图暂停] · 设置":u8"第一人称身体 [开] · 设置"):u8"第一人称身体 [关] · 设置",860);
 };
 m.page=page;
 m.action=action;
 m.load=[](const nlohmann::json& j){
  std::atomic_store(&firstperson::options,
   std::make_shared<const firstperson::Settings>(firstperson::readSettings(j)));
 };
 m.save=[](nlohmann::json& j){
  firstperson::writeSettings(j,*std::atomic_load(&firstperson::options));
 };
 // Local player data is requested separately; FPB does not need the full inventory.
 m.needsFrame=[] {return std::atomic_load(&firstperson::options)->enabled||firstperson::validatedLocal.load()||!firstperson::native::restoredVerified.load()||(freecamera::requested.load()&&freecamera::externalSession.load()&&freecamera::bodyClear.load());};
 m.frame=[](const dango::GameCameraFrame& frame) {
  // Keep the real player entity rendered while FreeCamera observes it.
  // onFrame still verifies the local handle/model/life state before opening
  // the original DrawModel gate; no extra entities or render calls are made.
  firstperson::recovery::beginFrame(frame.epoch);
  const bool detached=freecamera::enabled();
  firstperson::onFrame(frame,detached,detached&&freecamera::externalSession.load()&&freecamera::bodyClear.load(),render::bound.load());
  firstperson::recovery::afterFrame(frame,detached);
 };
 // First-person effects decorate the final native draw only.
 m.studioDraw=drawStudio;
 m.diagnostics=[] {
  const auto cfg=std::atomic_load(&firstperson::options);
  std::string result=" body="+std::to_string(cfg->enabled)+
   " compat="+firstperson::compatibilityLabel(cfg->compatibilityMode)+
   " view="+viewcompat::label(viewcompat::mode.load())+
   " action="+std::to_string(viewcompat::testAction.load())+
   " shoulder="+std::to_string(viewcompat::shoulderValue.load())+
   " gate="+std::to_string(firstperson::native::active.load())+
   " gateFailures="+std::to_string(firstperson::native::failures.load())+
   " identity="+std::to_string(firstperson::validatedLocal.load())+
   " identityStage="+firstperson::identityStage.load()+
   " actorMask="+std::to_string(firstperson::identityMask.load())+
   " actorReasons="+identityReasons(firstperson::identityMask.load())+
   " localModelIndex="+identityValue(firstperson::observedModelIndex.load())+
   " localTeam="+identityValue(firstperson::observedTeam.load())+
   " localHealth="+identityValue(firstperson::observedHealth.load())+
   " localLife="+identityValue(firstperson::observedLife.load())+
   " localDormant="+identityValue(firstperson::observedDormant.load())+
   " identityRefreshes="+std::to_string(firstperson::identityRefreshes.load())+
   " recognized="+std::to_string(bool(firstperson::effects::activeModel()))+
   " matches="+std::to_string(firstperson::effects::matched.load())+
   " shifted="+std::to_string(firstperson::effects::shifted.load())+
   " aligned="+std::to_string(firstperson::effects::dynamicApplied.load())+
   " rejected="+std::to_string(firstperson::effects::dynamicRejected.load())+
   " poseGood="+std::to_string(firstperson::effects::poseGood.load())+
   " poseBad="+std::to_string(firstperson::effects::poseBad.load())+
   " poseMissing="+std::to_string(firstperson::effects::poseMissing.load())+
   " poseHeaderBad="+std::to_string(firstperson::effects::poseHeaderBad.load())+
   " poseReadBad="+std::to_string(firstperson::effects::poseReadBad.load())+
   " poseNonfinite="+std::to_string(firstperson::effects::poseNonfinite.load())+
   " poseLastFailure="+firstperson::effects::poseLastFailure.load()+
   " poseLastBadBone="+std::to_string(firstperson::effects::poseLastBadBone.load())+
   " poseRetries="+std::to_string(firstperson::recovery::poseRetries.load())+
   " poseExhausted="+std::to_string(firstperson::recovery::poseExhausted.load())+
   " suspended="+std::to_string(firstperson::recoverySuspended.load())+
   " dynamic="+firstperson::effects::dynamicSource.load();
  if(cfg->enabled&&firstperson::nativePolicy(cfg->compatibilityMode)){
   using namespace firstperson::nativecamera;
   result+=" nativeReason="+std::string(viewcompat::nativeLabel(viewcompat::nativeReason.load()))+
    " input="+std::to_string(decisionInput.load())+" player="+std::to_string(decisionPlayer.load())+
    " slots="+std::to_string(decisionSlot0.load())+"/"+std::to_string(decisionSlot1.load())+
    " activeSlot="+std::to_string(decisionActiveSlot.load())+" rawVeto="+std::to_string(decisionRawVeto.load())+
    " query="+firstperson::inputtrust::label(decisionQueryState.load())+
    " inputReason="+decisionInputReason.load();
  }
  return result;
 };
 m.quiesce=[] {firstperson::native::disable();};
 m.stop=[] {firstperson::stop();};
 return m;
}
}
