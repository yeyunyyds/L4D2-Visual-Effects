#include "first_person_body_config.hpp"
#include "dango/json.hpp"
#include <cassert>
#include "first_person_shadow_policy.hpp"
int main(){
 using nlohmann::json;using namespace visual::firstperson;
 const json empty=json::object();
 // Factory defaults require an explicit user opt-in for native body display.
 const json baseline={{"firstPersonBody",{
  {"dynamicAnchor",true},{"enabled",false},
  {"fallbackEyeHeight",5.0},{"followCameraYaw",true},{"forward",-13.0},
  {"hideArms",true},{"hideHead",true},{"modelProfiles",json::array()},
  {"right",-1.0},{"step",1.0},{"up",-1.0},{"yawTrim",0.0},
  {"thirdPersonCompatibility",false}
 }}};
 Settings expected=readSettings(baseline),factory=readSettings(empty);
 assert(!factory.enabled&&factory.compatibilityMode==CompatibilityMode::Off);
 assert(expected.enabled==factory.enabled && expected.dynamicAnchor==factory.dynamicAnchor);
 assert(expected.forward==factory.forward&&expected.right==factory.right&&expected.up==factory.up);
 assert(expected.hideArms==factory.hideArms&&expected.hideHead==factory.hideHead);
 assert(expected.followCameraYaw==factory.followCameraYaw);
 assert(factory.forward==-13.f && factory.right==-1.f && factory.up==-1.f);
 assert(factory.hideHead&&factory.hideArms&&factory.dynamicAnchor&&factory.followCameraYaw&&factory.autoRecovery);
 assert(expected.autoRecovery);
 assert(!expected.suppressShadow&&!factory.suppressShadow);
 assert(adjust(factory,898)&&factory.suppressShadow);
 json savedShadow;writeSettings(savedShadow,factory);assert(readSettings(savedShadow).suppressShadow);
 assert(adjust(factory,898)&&!factory.suppressShadow);
 writeSettings(savedShadow,factory);assert(!readSettings(savedShadow).suppressShadow);
 shadow::Entry list[]={{4,1},{5,2},{4,3},{6,4}};int count=4;
 assert(shadow::exclude(list,count,4)&&count==2&&list[0].metadata==2&&list[1].metadata==4);
 count=4097;assert(!shadow::exclude(list,count,4));
 assert(adjust(factory,897)&&!factory.autoRecovery);
 json recoveryConfig;writeSettings(recoveryConfig,factory);assert(!readSettings(recoveryConfig).autoRecovery);
 assert(adjust(factory,897)&&factory.autoRecovery);

 const json invalid={{"firstPersonBody",{{"enabled","true"},{"forward",99999},{"clipHeight",-99},{"clipEnabled",true}}}};
 auto bad=readSettings(invalid);assert(!bad.enabled&&bad.forward==64.f);

 // Explicit old user preference is never overwritten by the new default.
 auto saved=json{{"firstPersonBody",{{"enabled",true},{"clipEnabled",true},{"clipHeight",71.f},
    {"forward",3.f},{"right",-2.f},{"up",6.f},{"tltpvCompatibility",true}}},{"tankPrediction",{{"enabled",false}}}};
 auto cfg=readSettings(saved);assert(cfg.enabled&&cfg.compatibilityMode==CompatibilityMode::Hybrid);
 assert(cfg.forward==3.f&&cfg.right==-2.f&&cfg.up==6.f);
 assert(!adjust(cfg,862)&&!adjust(cfg,870)&&!adjust(cfg,875));
 assert(adjust(cfg,886)&&cfg.compatibilityMode==CompatibilityMode::Native);
 assert(adjust(cfg,886)&&cfg.compatibilityMode==CompatibilityMode::Off);
 assert(adjust(cfg,886)&&cfg.compatibilityMode==CompatibilityMode::Guess);
 assert(adjust(cfg,886)&&cfg.compatibilityMode==CompatibilityMode::Hybrid);
 assert(adjust(cfg,876)&&cfg.forward==4.f);
 assert(adjust(cfg,883)&&cfg.forward==0&&cfg.right==0&&cfg.up==0);
 const auto configured=readSettings(saved);const auto original=cfg;
 restorePosition(cfg,configured);
 assert(cfg.forward==3.f&&cfg.right==-2.f&&cfg.up==6.f);
 assert(cfg.compatibilityMode==original.compatibilityMode&&cfg.hideHead==original.hideHead&&cfg.step==original.step);
 restorePosition(cfg,readSettings(empty));assert(cfg.forward==-13.f&&cfg.right==-1.f&&cfg.up==-1.f);
 assert(adjust(cfg,882)&&cfg.step==5.f);
 assert(adjust(cfg,884)&&!cfg.hideHead);
 assert(adjust(cfg,885)&&!cfg.hideArms);
 assert(adjust(cfg,887)&&!cfg.dynamicAnchor);
 assert(adjust(cfg,888)&&!cfg.followCameraYaw);
 assert(adjust(cfg,889)&&cfg.fallbackEyeHeight==6);
 assert(adjust(cfg,891)&&cfg.yawTrim==5);
 assert(!adjust(cfg,860));
 writeSettings(saved,cfg);
 assert(saved.at("tankPrediction").at("enabled")==false);
 assert(!saved.at("firstPersonBody").contains("clipEnabled"));
 assert(!saved.at("firstPersonBody").contains("clipHeight"));
 assert(!saved.at("firstPersonBody").contains("tltpvCompatibility"));
 assert(saved.at("firstPersonBody").at("thirdPersonCompatibility")==true);
 assert(readSettings(saved).compatibilityMode==CompatibilityMode::Hybrid);
 assert(saved.at("firstPersonBody").at("thirdPersonCompatibilityMode")=="hybrid");
 cfg.compatibilityMode=CompatibilityMode::Guess;writeSettings(saved,cfg);
 assert(readSettings(saved).compatibilityMode==CompatibilityMode::Guess);
 saved["firstPersonBody"]["thirdPersonCompatibility"]=false;
 assert(readSettings(saved).compatibilityMode==CompatibilityMode::Guess);
 for(const auto& old:{"strict","test","hybrid"}){
  saved["firstPersonBody"]["thirdPersonCompatibilityMode"]=old;
  assert(readSettings(saved).compatibilityMode==CompatibilityMode::Hybrid);
 }
 for(const auto& old:{"loose","guess"}){
  saved["firstPersonBody"]["thirdPersonCompatibilityMode"]=old;
  assert(readSettings(saved).compatibilityMode==CompatibilityMode::Guess);
 }
 saved["firstPersonBody"]["thirdPersonCompatibilityMode"]="native";
 assert(readSettings(saved).compatibilityMode==CompatibilityMode::Native);
 saved["firstPersonBody"]["thirdPersonCompatibilityMode"]="invalid";
 assert(readSettings(saved).compatibilityMode==CompatibilityMode::Off);

 // If both legacy and neutral names exist, the neutral name has precedence.
 json conflicting={{"firstPersonBody",{{"tltpvCompatibility",true},{"thirdPersonCompatibility",false}}}};
 assert(readSettings(conflicting).compatibilityMode==CompatibilityMode::Off);
 writeSettings(saved,Settings{});
 assert(!readSettings(saved).enabled&&readSettings(saved).compatibilityMode==CompatibilityMode::Off);
}
