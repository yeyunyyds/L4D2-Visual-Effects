#include "first_person_draw_plan.hpp"
#include <cassert>
using namespace visual::firstperson;
using visual::viewcompat::Mode;
using presentation::Path;
int main(){
 for(auto m:{CompatibilityMode::Guess,CompatibilityMode::Hybrid,CompatibilityMode::Native}){
  for(int shoulder:{-1,0,1}){
   assert(presentation::choose(m,Mode::First,false,shoulder,true)==Path::Full);
   assert(presentation::choose(m,Mode::First,false,shoulder,false)==Path::Native);
   assert(presentation::choose(m,Mode::Third,true,shoulder,true)==Path::Native);
   assert(presentation::choose(m,Mode::Unknown,false,shoulder,true)==Path::Native);
  }
 }
 assert(presentation::choose(CompatibilityMode::Off,Mode::Unknown,false,0,true)==Path::Full);
}
