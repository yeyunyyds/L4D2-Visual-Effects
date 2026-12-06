#pragma once
#include <cstdint>
#include <string_view>
namespace visual::nativecontext {
inline int localRenderMode(bool local,int observer,bool hltvOverride,int input,int player,bool rawVeto) noexcept {
 if(!local||observer!=0||hltvOverride)return -1;
 if(input==1||player==1)return 2;
 return input==0&&player==0&&!rawVeto?1:-1;
}
inline bool targetClass(std::string_view name) noexcept {
 return name=="CTerrorPlayer"||name=="SurvivorBot"||name=="NextBotCombatCharacter"||
 name=="CCSPlayer"||name=="CBasePlayer"||name=="Tank"||name=="CTankRock"||
 name=="TankRock"||name=="CBaseCSGrenadeProjectile";
}
struct AnchorQualification {
 unsigned matches=0;bool rejected=false;uint64_t lastFrame=0;
 bool ready()const noexcept{return matches>=24&&!rejected;}
 void compare(uint64_t frame,bool agrees)noexcept{
  if(!frame||frame<=lastFrame)return;
  lastFrame=frame;
  if(!agrees){rejected=true;return;}
  if(matches<24)++matches;
 }
};
}
