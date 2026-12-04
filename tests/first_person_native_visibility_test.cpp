#include "first_person_native_visibility.hpp"
#include <cassert>
using namespace visual::firstperson;
int main(){
 using freecamerabody::Mode;
 assert(visibility::allowNativeGate(Mode::NormalView,CompatibilityMode::Test,visual::viewcompat::Mode::First,1));
 assert(!visibility::allowNativeGate(Mode::NormalView,CompatibilityMode::Test,visual::viewcompat::Mode::Third,0));
 assert(visibility::allowNativeGate(Mode::WorldAnchored,CompatibilityMode::Strict,visual::viewcompat::Mode::Unknown,-1));
 assert(visibility::allowNativeGate(Mode::WorldAnchored,CompatibilityMode::Strict,visual::viewcompat::Mode::Third,1));
 assert(!visibility::allowNativeGate(Mode::NativeThirdPerson,CompatibilityMode::Strict,visual::viewcompat::Mode::First,0));
 assert(visibility::allowNativeGate(Mode::NormalView,CompatibilityMode::Strict,visual::viewcompat::Mode::First,0));
 assert(!visibility::allowNativeGate(Mode::NormalView,CompatibilityMode::Strict,visual::viewcompat::Mode::Third,0));
 assert(!visibility::allowNativeGate(Mode::NormalView,CompatibilityMode::Strict,visual::viewcompat::Mode::Unknown,0));
 assert(!visibility::allowNativeGate(Mode::NormalView,CompatibilityMode::Strict,visual::viewcompat::Mode::First,1));
 assert(!visibility::allowNativeGate(Mode::NormalView,CompatibilityMode::Off,visual::viewcompat::Mode::Unknown,1));
 assert(visibility::allowNativeGate(Mode::NormalView,CompatibilityMode::Off,visual::viewcompat::Mode::Unknown,0));
 assert(visibility::allowNativeGate(Mode::NormalView,CompatibilityMode::Off,visual::viewcompat::Mode::Unknown,-1)); 
 for(auto mode:{visual::viewcompat::Mode::First,visual::viewcompat::Mode::Third,visual::viewcompat::Mode::Unknown}){
  for(int shoulder:{-1,0,1})assert(visibility::allowNativeGate(Mode::NormalView,CompatibilityMode::Loose,mode,shoulder));
  assert(visibility::allowLooseCosmetics(mode)==(mode==visual::viewcompat::Mode::First));
 }
 assert(!visibility::allowNativeGate(Mode::NativeThirdPerson,CompatibilityMode::Loose,visual::viewcompat::Mode::First,1));
 assert(visibility::allowNativeGate(Mode::WorldAnchored,CompatibilityMode::Loose,visual::viewcompat::Mode::Third,1));
}
