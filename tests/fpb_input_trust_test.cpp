#include "fpb_input_trust.hpp"
#include "fpb_shadow_view_policy.hpp"
#include <cassert>
using namespace visual::firstperson;
using namespace inputtrust;
using visual::viewcompat::Mode;
using visual::viewcompat::Observation;
int main(){
 assert(consensus(0,0)==0&&consensus(1,1)==1);
 assert(consensus(0,1)==-1&&consensus(1,0)==-1&&consensus(-1,0)==-1&&consensus(2,2)==-1);
 assert(classify(false,true,true,true,true)==QueryState::Invalid);
 assert(classify(true,false,false,false,false)==QueryState::Unavailable);
 assert(classify(true,true,false,false,false)==QueryState::Redirected);
 assert(classify(true,true,true,false,false)==QueryState::Unavailable);
 assert(classify(true,true,true,true,false)==QueryState::ModifiedCode);
 assert(classify(true,true,true,true,true)==QueryState::Original);
 for(auto state:{QueryState::Invalid,QueryState::Unavailable,QueryState::Redirected,QueryState::ModifiedCode}){
  assert(trusted(state,0)==-1&&trusted(state,1)==-1);
 }
 assert(trusted(QueryState::Original,0)==0&&trusted(QueryState::Original,1)==1&&trusted(QueryState::Original,2)==-1);
 Observation first{Mode::First,0,62},third{Mode::Third,90,62},unknown{};
 assert(shadowview::guardedRaw(0,first,true)==0);
 assert(shadowview::guardedRaw(0,third,true)==1);
 assert(shadowview::guardedRaw(0,unknown,true)==-1);
 assert(shadowview::guardedRaw(0,first,false)==-1);
 assert(shadowview::guardedRaw(1,first,true)==1);
 shadowview::Policy p;
 auto r=p.update(0,0,0,0,third,true,true,100,1);
 assert(r.d==Mode::First&&r.b==Mode::Unknown&&r.c==Mode::Third);
 r=p.update(0,0,0,0,third,true,true,196,1);
 assert(r.d==Mode::First&&r.b==Mode::First&&r.c==Mode::Third);
 r=p.update(0,0,-1,1,first,true,true,200,1);
 assert(r.b==Mode::Third&&r.c==Mode::Third);
 r=p.update(1,0,0,0,first,true,true,210,1);
 assert(r.b==Mode::Third&&r.c==Mode::Third&&r.d==Mode::Third);
 r=p.update(0,0,0,0,first,true,true,220,1);
 assert(r.b==Mode::Third&&r.c==Mode::Third&&r.d==Mode::Third);
 r=p.update(0,0,0,0,first,true,true,316,1);
 assert(r.b==Mode::First&&r.c==Mode::First&&r.d==Mode::First);
 p.reset();
 r=p.update(0,0,-1,0,unknown,true,false,400,2);
 assert(r.b==Mode::Unknown&&r.c==Mode::Unknown&&r.d==Mode::Unknown);
 p.reset();
 r=p.update(0,0,-1,0,first,true,true,500,3,1,0);
 assert(r.raw==-1&&r.bSlot[0]==Mode::Third&&r.bSlot[1]==Mode::Unknown);
 r=p.update(0,0,-1,0,first,true,true,596,3,1,0);
 assert(r.bSlot[0]==Mode::Third&&r.bSlot[1]==Mode::First);
 assert(r.cSlot[0]==Mode::Third&&r.cSlot[1]==Mode::First);
 assert(r.b==Mode::First); // consensus unknown: ordinary Hybrid fallback
 // Raw positives are fallback-only; invalid or zero never authorize.
 using visual::firstperson::inputtrust::rawVeto;
 assert(rawVeto(-1,1,0));assert(rawVeto(-1,1,1));
 assert(!rawVeto(-1,0,0));assert(!rawVeto(-1,0,1));
 assert(!rawVeto(-1,1,-1));assert(!rawVeto(0,1,1));
 assert(!rawVeto(1,1,1));assert(!rawVeto(-1,1,0,1));
 assert(rawVeto(-1,0,1,1));
}
