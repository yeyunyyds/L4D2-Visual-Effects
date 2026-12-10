#include "../src/fpb_identity_policy.hpp"
#include <cassert>
using namespace visual::firstperson::identitypolicy;
int main(){
 assert(actor(true,true,2,100,std::uint8_t(0),false)==0);
 assert(actor(true,true,2,0,std::uint8_t(0),false)==Dead);
 assert(actor(true,true,3,100,std::uint8_t(0),false)==WrongTeam);
 assert(actor(true,true,2,100,std::uint8_t(1),false)==NotAlive);
 assert(actor(true,true,2,100,std::uint8_t(0),true)==Dormant);
 assert(actor(true,true,{}, {},{},false)==(TeamMissing|HealthMissing|LifeMissing));
 assert(actor(false,false,{},{},{},{})==NoRecord);
 assert(model({})==Model::Missing);
 assert(model(0)==Model::Invalid&&model(-1)==Model::Invalid);
 assert(model(-2)==Model::ExtendedCandidate&&model(-32768)==Model::ExtendedCandidate);
 assert(model(42)==Model::Ordinary);
 assert(!ready(Model::Missing,true)&&!ready(Model::Invalid,true));
 assert(!ready(Model::ExtendedCandidate,false)&&ready(Model::ExtendedCandidate,true));
 assert(ready(Model::Ordinary,false));
 assert(incomplete(TeamMissing,Model::Ordinary)&&incomplete(0,Model::Missing));
 assert(!incomplete(Dead,Model::Ordinary));
 assert(recent(2000,1,2000)&&!recent(2002,1,2000)&&!recent(1,2,2000)&&!recent(1,0,2000));
}
