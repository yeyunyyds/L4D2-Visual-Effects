#include "native_target_policy.hpp"
#include <cassert>
#include <initializer_list>
int main(){
 using namespace visual::nativecontext;
 assert(localRenderMode(true,0,false,0,0,false)==1);
 assert(localRenderMode(true,0,false,1,-1,false)==2);
 assert(localRenderMode(true,0,false,-1,1,false)==2);
 assert(localRenderMode(true,0,false,0,0,true)==-1);
 assert(localRenderMode(false,0,false,0,0,false)==-1);
 assert(localRenderMode(true,4,false,0,0,false)==-1);
 assert(localRenderMode(true,0,true,0,0,false)==-1);
 assert(localRenderMode(true,0,false,-1,0,false)==-1);
 for(auto name:{"CTerrorPlayer","SurvivorBot","NextBotCombatCharacter","CCSPlayer","CBasePlayer","Tank","CTankRock","TankRock","CBaseCSGrenadeProjectile"}){assert(targetClass(name));}
 assert(!targetClass("CInfected"));assert(!targetClass("CPropDynamic"));
 assert(tankLayout(0x5b649c,0x5b63e4,0x69fb98,0x69fc18)==TankLayout::TerrorPlayer);
 assert(tankLayout(0x60cd9c,0x60cce4,0x6a9984,0x6a9a08)==TankLayout::Tank);
 assert(tankLayout(0x60cd9c,0x5b63e4,0x6a9984,0x69fc18)==TankLayout::Unknown);
 assert(tankLayout(0x60cd9c,0x60cce4,0x6a9984,0)==TankLayout::Unknown);
 assert(ownTankOrigin(3,0xffffffffu));assert(!ownTankOrigin(2,0xffffffffu));assert(!ownTankOrigin(3,1));
 AnchorQualification q;for(unsigned i=1;i<24;++i){q.compare(i,true);q.compare(i,true);assert(!q.ready());}
 q.compare(24,true);assert(q.ready());q.compare(25,false);assert(!q.ready());
 for(unsigned i=26;i<60;++i){q.compare(i,true);}assert(!q.ready());
}
