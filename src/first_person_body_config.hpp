#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
namespace visual::firstperson {
struct ModelProfile {
 std::string model;
 std::uint32_t checksum=0;
 float forward=0,right=0,up=0,yaw=0;
};
inline bool validModelKey(const std::string& name){
 return !name.empty()&&name.size()<=180&&std::all_of(name.begin(),name.end(),[](unsigned char c){return c>=32 && c!=127;});
}
enum class CompatibilityMode { Off, Guess, Hybrid, Native };
inline bool nativePolicy(CompatibilityMode m) noexcept {return m==CompatibilityMode::Native;}
inline bool compositePolicy(CompatibilityMode m) noexcept {return m==CompatibilityMode::Hybrid||nativePolicy(m);}
inline bool compatibilityEnabled(CompatibilityMode mode) noexcept {return mode!=CompatibilityMode::Off;}
inline const char* compatibilityLabel(CompatibilityMode mode) noexcept {
 switch(mode){case CompatibilityMode::Guess:return "guess";case CompatibilityMode::Hybrid:return "hybrid";case CompatibilityMode::Native:return "native";default:return "off";}
}
inline const char* compatibilityMenuLabel(CompatibilityMode mode) noexcept {
 switch(mode){case CompatibilityMode::Guess:return u8"第三人称视角兼容：[猜测]";case CompatibilityMode::Hybrid:return u8"第三人称视角兼容：[复合]";case CompatibilityMode::Native:return u8"第三人称视角兼容：[原生]";default:return u8"第三人称视角兼容：[关闭]";}
}
struct Settings {
 bool enabled=false,hideHead=true,hideArms=true;
 CompatibilityMode compatibilityMode=CompatibilityMode::Off;
 // User-adjusted view preset, not a universal per-model calibration.
 bool suppressShadow=false,dynamicAnchor=true,followCameraYaw=true,autoRecovery=true;
 float forward=-13.f,right=-1.f,up=-1.f,step=1;
 float fallbackEyeHeight=5.f,yawTrim=0.f;
 std::vector<ModelProfile> modelProfiles;
};
inline void normalize(Settings& s){
 auto clamp=[](float v,float lower,float upper,float fallback){return std::isfinite(v)?std::clamp(v,lower,upper):fallback;};
 s.forward=clamp(s.forward,-64.f,64.f,0.f);
 s.right=clamp(s.right,-64.f,64.f,0.f);
 s.up=clamp(s.up,-64.f,64.f,0.f);
 s.step=(s.step==.5f||s.step==1.f||s.step==5.f)?s.step:1.f;
 s.fallbackEyeHeight=clamp(s.fallbackEyeHeight,-8.f,24.f,5.f);
 s.yawTrim=clamp(s.yawTrim,-40.f,40.f,0.f);
 std::vector<ModelProfile> clean;
 for(auto p:s.modelProfiles){
  if(!validModelKey(p.model))continue;
  p.forward=clamp(p.forward,-64,64,0);
  p.right=clamp(p.right,-64,64,0);
  p.up=clamp(p.up,-64,64,0);
  p.yaw=clamp(p.yaw,-40,40,0);
  bool already=false;
  for(const auto& e:clean)if(e.model==p.model&&e.checksum==p.checksum){already=true;break;}
  if(!already && clean.size()<64)clean.push_back(std::move(p));
 }
 s.modelProfiles=std::move(clean);
}
inline const ModelProfile* profile(const Settings& s,const std::string& key,std::uint32_t checksum) {
 for(const auto& p:s.modelProfiles)if(p.model==key&&p.checksum==checksum)return &p;
 return nullptr;
}
inline bool storeForModel(Settings& s,const std::string& key,std::uint32_t checksum){
 if(!validModelKey(key))return false;
 auto* found=const_cast<ModelProfile*>(profile(s,key,checksum));
 if(!found){
  if(s.modelProfiles.size()>=64)return false;
  s.modelProfiles.push_back(ModelProfile{key,checksum});
  found=&s.modelProfiles.back();
 }
 found->forward+=s.forward;found->right+=s.right;found->up+=s.up;found->yaw+=s.yawTrim;
 s.forward=s.right=s.up=s.yawTrim=0.f;
 normalize(s);return true;
}
inline bool eraseForModel(Settings& s,const std::string& key,std::uint32_t checksum){
 auto old=s.modelProfiles.size();
 s.modelProfiles.erase(std::remove_if(s.modelProfiles.begin(),s.modelProfiles.end(),[&](const ModelProfile& p){
  return p.model==key&&p.checksum==checksum;
 }),s.modelProfiles.end());
 return s.modelProfiles.size()!=old;
}
template<class Json> Settings readSettings(const Json& root){
 Settings s{};auto it=root.find("firstPersonBody");
 if(it==root.end()||!it->is_object())return s;
 auto readBool=[&](const char* key,bool& value){auto v=it->find(key);if(v!=it->end()&&v->is_boolean())value=v->template get<bool>();};
 auto readFloat=[&](const char* key,float& value){auto v=it->find(key);if(v!=it->end()&&v->is_number())value=v->template get<float>();};
 readBool("enabled",s.enabled);
 // Read the retired key first; the neutral name takes priority when both exist.
 bool legacyCompatibility=false;
 readBool("tltpvCompatibility",legacyCompatibility);
 readBool("thirdPersonCompatibility",legacyCompatibility);
 s.compatibilityMode=legacyCompatibility?CompatibilityMode::Hybrid:CompatibilityMode::Off;
 auto mode=it->find("thirdPersonCompatibilityMode");
 if(mode!=it->end()&&mode->is_string()){
  auto value=mode->template get<std::string>();
  if(value=="strict"||value=="test"||value=="hybrid")s.compatibilityMode=CompatibilityMode::Hybrid;
  else if(value=="loose"||value=="guess")s.compatibilityMode=CompatibilityMode::Guess;
  else if(value=="native")s.compatibilityMode=CompatibilityMode::Native;
  else if(value=="off")s.compatibilityMode=CompatibilityMode::Off;
 }
 readBool("hideHead",s.hideHead);readBool("hideArms",s.hideArms);
 readBool("suppressShadow",s.suppressShadow);readBool("autoRecovery",s.autoRecovery);readBool("dynamicAnchor",s.dynamicAnchor);readBool("followCameraYaw",s.followCameraYaw);
 readFloat("forward",s.forward);
 readFloat("right",s.right);readFloat("up",s.up);readFloat("step",s.step);
 readFloat("fallbackEyeHeight",s.fallbackEyeHeight);readFloat("yawTrim",s.yawTrim);
 auto profiles=it->find("modelProfiles");
 if(profiles!=it->end()&&profiles->is_array())for(const auto& entry:*profiles){
  if(!entry.is_object()||s.modelProfiles.size()>=64)break;
  auto m=entry.find("model"),c=entry.find("checksum");
  if(m==entry.end()||!m->is_string()||c==entry.end()||!c->is_number_unsigned())continue;
  ModelProfile p;p.model=m->template get<std::string>();
  if(!validModelKey(p.model))continue;
  auto checksum=c->template get<std::uint64_t>();if(checksum>UINT32_MAX)continue;
  p.checksum=static_cast<std::uint32_t>(checksum);
  auto read=[&](const char* k,float& v){auto value=entry.find(k);if(value!=entry.end()&&value->is_number())v=value->template get<float>();};
  read("forward",p.forward);read("right",p.right);read("up",p.up);read("yaw",p.yaw);
  s.modelProfiles.push_back(std::move(p));
 }
 normalize(s);return s;
}
template<class Json> void writeSettings(Json& root,const Settings& settings){
 Settings s=settings;normalize(s);
 Json array=Json::array();
 for(const auto& p:s.modelProfiles)
  array.push_back(Json{{"model",p.model},{"checksum",p.checksum},{"forward",p.forward},
   {"right",p.right},{"up",p.up},{"yaw",p.yaw}});
 root["firstPersonBody"]=Json{{"enabled",s.enabled},
  {"thirdPersonCompatibility",compatibilityEnabled(s.compatibilityMode)},
  {"thirdPersonCompatibilityMode",compatibilityLabel(s.compatibilityMode)},
  {"hideHead",s.hideHead},{"hideArms",s.hideArms},
  {"suppressShadow",s.suppressShadow},{"dynamicAnchor",s.dynamicAnchor},{"autoRecovery",s.autoRecovery},{"followCameraYaw",s.followCameraYaw},
  {"forward",s.forward},{"right",s.right},
  {"up",s.up},{"step",s.step},{"fallbackEyeHeight",s.fallbackEyeHeight},
  {"yawTrim",s.yawTrim},{"modelProfiles",std::move(array)}};
}
inline void restorePosition(Settings& s,const Settings& saved) noexcept {
 s.forward=saved.forward;s.right=saved.right;s.up=saved.up;
}
inline bool adjust(Settings& s,std::uintptr_t id){
 switch(id){
 case 876:s.forward+=s.step;break;case 877:s.forward-=s.step;break;
 case 878:s.right+=s.step;break;case 879:s.right-=s.step;break;
 case 880:s.up+=s.step;break;case 881:s.up-=s.step;break;
 case 882:s.step=s.step==.5f?1.f:s.step==1.f?5.f:.5f;break;
 case 883:s.forward=s.right=s.up=0;break;
 case 884:s.hideHead=!s.hideHead;break;case 885:s.hideArms=!s.hideArms;break;
 case 886:s.compatibilityMode=s.compatibilityMode==CompatibilityMode::Off?CompatibilityMode::Guess:
     s.compatibilityMode==CompatibilityMode::Guess?CompatibilityMode::Hybrid:
     s.compatibilityMode==CompatibilityMode::Hybrid?CompatibilityMode::Native:CompatibilityMode::Off;break;
 case 887:s.dynamicAnchor=!s.dynamicAnchor;break;
 case 888:s.followCameraYaw=!s.followCameraYaw;break;
 case 889:s.fallbackEyeHeight+=1;break;case 890:s.fallbackEyeHeight-=1;break;
 case 891:s.yawTrim+=5;break;case 892:s.yawTrim-=5;break;
 case 893:s.yawTrim=0;break;
 case 898:s.suppressShadow=!s.suppressShadow;break;
 case 897:s.autoRecovery=!s.autoRecovery;break;
 default:return false;
 }
 normalize(s);return true;
}
}
