#include "first_person_native_visibility.hpp"
#include <cassert>
using namespace visual::firstperson;
int main(){
 using freecamerabody::Mode;using V=visual::viewcompat::Mode;
 for(auto m:{CompatibilityMode::Off,CompatibilityMode::Guess,CompatibilityMode::Hybrid,CompatibilityMode::Native}){
  assert(visibility::allowNativeGate(Mode::WorldAnchored,m,V::Unknown,1,true));
  assert(!visibility::allowNativeGate(Mode::NativeThirdPerson,m,V::First,0));
 }
 for(int shoulder:{-1,0,1}){
  for(auto m:{CompatibilityMode::Hybrid,CompatibilityMode::Native}){
   assert(visibility::allowNativeGate(Mode::NormalView,m,V::First,shoulder));
   assert(!visibility::allowNativeGate(Mode::NormalView,m,V::Third,shoulder));
   assert(!visibility::allowNativeGate(Mode::NormalView,m,V::Unknown,shoulder));
  }
  for(auto v:{V::First,V::Third,V::Unknown}){
   assert(visibility::allowNativeGate(Mode::NormalView,CompatibilityMode::Guess,v,shoulder));
   assert(!visibility::allowNativeGate(Mode::NormalView,CompatibilityMode::Guess,v,shoulder,true));
  }
 }
 assert(!visibility::allowNativeGate(Mode::NormalView,CompatibilityMode::Off,V::Unknown,1));
 assert(visibility::allowNativeGate(Mode::NormalView,CompatibilityMode::Off,V::Unknown,0));
}
