#pragma once
#include <cstdint>
#include <string_view>
namespace visual::nativecontext {
inline int localRenderMode(bool local,int observer,bool hltvOverride,int input,int player,bool rawVeto) noexcept {
 if(!local||observer!=0||hltvOverride)return -1;
 if(input==1||player==1)return 2;
 return input==0&&player==0&&!rawVeto?1:-1;
}
// Exact paired MSVC vtables and Complete Object Locators for the disk profile.
// A shared method address is not by itself proof of the object layout.
enum class TankLayout { Unknown, TerrorPlayer, Tank };
inline TankLayout tankLayout(uint32_t primary,uint32_t secondary,uint32_t primaryCol,uint32_t secondaryCol) noexcept {
 if(primary==0x5b649c&&secondary==0x5b63e4&&primaryCol==0x69fb98&&secondaryCol==0x69fc18)return TankLayout::TerrorPlayer;
 if(primary==0x60cd9c&&secondary==0x60cce4&&primaryCol==0x6a9984&&secondaryCol==0x6a9a08)return TankLayout::Tank;
 return TankLayout::Unknown;
}
// Conservative non-forwarding subset: no rescue forwarding (team 3),
// no attached entity handle, and the verified getter chain.
inline bool ownTankOrigin(int team,uint32_t parent) noexcept{return team==3&&parent==0xffffffffu;}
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
