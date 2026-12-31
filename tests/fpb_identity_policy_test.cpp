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
 assert(model(-2)==Model::Extended&&model(-32768)==Model::Extended);
 assert(model(42)==Model::Ordinary);
 assert(!eligible(Model::Missing)&&!eligible(Model::Invalid));
 assert(eligible(Model::Extended)&&eligible(Model::Ordinary));
 // Every signed 16-bit input is accepted except the two reserved values.
 for(int i=-32768;i<=32767;++i)assert(eligible(model(i))==(i!=0&&i!=-1));
 assert(incomplete(TeamMissing,Model::Ordinary)&&incomplete(0,Model::Missing));
 assert(!incomplete(Dead,Model::Ordinary));
}
