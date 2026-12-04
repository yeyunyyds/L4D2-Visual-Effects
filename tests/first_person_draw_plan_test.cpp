#include "first_person_draw_plan.hpp"
#include <cassert>
using namespace visual::firstperson;
using visual::viewcompat::Mode;
using presentation::Path;
int main(){
 assert(presentation::choose(CompatibilityMode::Test,Mode::First,false,1,true)==Path::Full);
 assert(presentation::choose(CompatibilityMode::Test,Mode::Third,true,0,true)==Path::Native);
 assert(presentation::choose(CompatibilityMode::Strict,Mode::First,false,0,true)==Path::Full);
 assert(presentation::choose(CompatibilityMode::Strict,Mode::First,false,1,true)==Path::Native);
 assert(presentation::choose(CompatibilityMode::Strict,Mode::Third,true,0,false)==Path::ReturningHead);
 assert(presentation::choose(CompatibilityMode::Strict,Mode::Third,false,0,false)==Path::Native);
 assert(presentation::choose(CompatibilityMode::Strict,Mode::Unknown,false,0,true)==Path::Native);
 assert(presentation::choose(CompatibilityMode::Loose,Mode::Third,true,0,true)==Path::Native);
 assert(presentation::choose(CompatibilityMode::Off,Mode::Unknown,false,0,true)==Path::Full);
}
