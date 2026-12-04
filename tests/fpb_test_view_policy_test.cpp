#include "fpb_test_view_policy.hpp"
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
 Settings cfg;assert(adjust(cfg,886)&&cfg.compatibilityMode==CompatibilityMode::Strict);
 assert(adjust(cfg,886)&&cfg.compatibilityMode==CompatibilityMode::Loose);
 assert(adjust(cfg,886)&&cfg.compatibilityMode==CompatibilityMode::Test);
 nlohmann::json j;writeSettings(j,cfg);assert(readSettings(j).compatibilityMode==CompatibilityMode::Test);
 assert(adjust(cfg,886)&&cfg.compatibilityMode==CompatibilityMode::Off);
}
