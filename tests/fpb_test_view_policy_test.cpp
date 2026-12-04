#include "fpb_test_view_policy.hpp"
#include "fpb_native_view_policy.hpp"
#include "first_person_body_config.hpp"
#include "dango/json.hpp"
#include <cassert>
using namespace visual::viewcompat;
int main(){
 TestLatch s;
 Observation first{Mode::First,0,62},third{Mode::Third,90,80},unknown{};
 assert(s.update(0,0,unknown,true,100,1)==Mode::First);
 assert(s.update(1,0,first,true,110,1)==Mode::Third);
 assert(s.update(0,0,third,true,120,1)==Mode::Third);
 assert(s.update(0,0,first,true,150,1)==Mode::Third);
 assert(s.update(0,0,first,true,246,1)==Mode::First);
 assert(s.update(1,0,first,true,250,1)==Mode::Third);
 assert(s.update(0,0,first,true,2000,1)==Mode::Third);
 assert(s.update(0,0,first,true,2096,1)==Mode::First);
 s.reset();
 assert(s.update(0,1,first,true,100,1)==Mode::Unknown);
 assert(s.update(0,1,first,true,196,1)==Mode::First);
 assert(s.update(0,1,third,true,200,1)==Mode::Third);
 assert(s.update(2,0,third,true,210,1)==Mode::Third);
 assert(s.update(-1,0,third,true,220,1)==Mode::Third);
 assert(s.update(0,0,first,true,230,2)==Mode::First);
 using namespace visual::firstperson;
 Settings cfg;assert(adjust(cfg,886)&&cfg.compatibilityMode==CompatibilityMode::Guess);
 assert(adjust(cfg,886)&&cfg.compatibilityMode==CompatibilityMode::Hybrid);
 assert(adjust(cfg,886)&&cfg.compatibilityMode==CompatibilityMode::Native);
 nlohmann::json j;writeSettings(j,cfg);assert(readSettings(j).compatibilityMode==CompatibilityMode::Native);
 assert(adjust(cfg,886)&&cfg.compatibilityMode==CompatibilityMode::Off);
 NativeLatch n;
 assert(n.update(0,-1,1,Mode::First,first,true,100,1)==Mode::Third);
 assert(n.update(0,1,-1,Mode::First,first,true,110,1)==Mode::Third);
 assert(n.update(0,0,-1,Mode::First,third,true,120,1)==Mode::Third);
 assert(n.update(0,0,0,Mode::First,first,true,130,1)==Mode::Third);
 assert(n.update(0,0,0,Mode::First,first,true,226,1)==Mode::First);
 assert(n.update(0,-1,0,Mode::Third,third,true,240,1)==Mode::Third);
 assert(n.reason==NativeReason::Fallback);
 assert(n.update(1,0,0,Mode::First,first,true,250,1)==Mode::Third);
 assert(n.update(0,-1,0,Mode::First,first,true,260,1)==Mode::Third);
 assert(n.update(0,-1,0,Mode::First,first,true,356,1)==Mode::First);
 assert(n.update(0,0,0,Mode::Third,third,true,400,2)==Mode::Unknown);
 assert(n.update(0,0,0,Mode::Third,third,true,496,2)==Mode::First);
 assert(n.update(0,0,0,Mode::First,first,false,500,2)==Mode::Unknown);
}
