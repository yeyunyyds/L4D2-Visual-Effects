#include "first_person_recovery_policy.hpp"
#include <cassert>
using namespace visual::firstperson::recovery;
int main(){
 Policy p;assert(p.beginEpoch(5));assert(!p.beginEpoch(5));
 assert(p.due(100));assert(p.sample(100,true,false)==Action::None);
 assert(!p.due(1099)); // run() performs the single scheduled poll at 1100.
 auto run=[&](std::uint64_t start,Action expected){
  for(auto t=start;t<start+5000;t+=100){assert(p.due(t));assert(p.sample(t,false,true)==Action::None);}
  assert(p.sample(start+5000,false,true)==expected);
 };
 run(1100,Action::Reset);assert(p.attempted&&!p.suspended);
 // Reset must get an entirely new window; a third-person/FreeCamera gap
 // interrupts the window but does not grant an extra retry.
 assert(p.sample(6200,false,true)==Action::None);
 p.interrupt();assert(p.attempted);
 run(7000,Action::Suspend);assert(p.suspended&&!p.due(13000));
 assert(p.sample(14000,true,true)==Action::None&&p.suspended);
 assert(!p.beginEpoch(5)&&p.suspended);assert(p.beginEpoch(6)&&!p.suspended&&!p.attempted);
 // Recovery success re-arms the one retry.
 run(15000,Action::Reset);
 assert(p.sample(20100,true,false)==Action::None&&!p.attempted);
 run(21100,Action::Reset);
 // Render pause/large time jump and geometry unknown cannot count as
 // five continuous seconds. Healthy sampling is limited to once a second.
 assert(p.sample(26200,false,true)==Action::None);
 assert(p.sample(40000,false,true)==Action::None);
 assert(p.sample(40100,false,false)==Action::None&&!p.timing);
 assert(p.attempted);
 run(41100,Action::Suspend);
}
