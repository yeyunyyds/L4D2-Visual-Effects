#include "draw_trace.hpp"
#include <cassert>
#include <initializer_list>
int main(){
 using namespace visual::drawtrace;
 assert(next(Mode::Off)==Mode::Observe);
 assert(next(Mode::Observe)==Mode::Simulate);
 assert(next(Mode::Simulate)==Mode::ForceNormal);
 assert(next(Mode::ForceNormal)==Mode::Off);
 for(auto m:{Mode::Off,Mode::Observe,Mode::ForceNormal})assert(!inject(m,true,false));
 assert(inject(Mode::Simulate,true,false));
 assert(!inject(Mode::Simulate,false,false));
 assert(!inject(Mode::Simulate,true,true));
}
