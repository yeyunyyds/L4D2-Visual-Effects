#include "../src/fpb_pose_retry_policy.hpp"
#include <cassert>
using namespace visual::firstperson::recovery;
int main(){
 PoseRetry p;
 for(int i=0;i<4;++i)assert(p.sample(1000,0,200)==PoseAction::None);
 assert(p.sample(1000,0,200)==PoseAction::Retry);
 p.interrupt();
 for(int i=0;i<4;++i)assert(p.sample(1000,0,200)==PoseAction::None);
 assert(p.sample(1000,0,200)==PoseAction::Exhausted);
 assert(p.sample(1000,0,200)==PoseAction::None);
 for(int i=0;i<5;++i)assert(p.sample(1000,200,0)==PoseAction::None);
 assert(!p.attempted);
 for(int i=0;i<4;++i)assert(p.sample(1000,0,200)==PoseAction::None);
 assert(p.sample(1000,1,200)==PoseAction::None&&p.badMs==0);
 assert(p.sample(1000,0,0)==PoseAction::None);
 for(int i=0;i<4;++i)assert(p.sample(1000,0,200)==PoseAction::None);
 assert(p.sample(2001,0,200)==PoseAction::None&&p.badMs==0);
 for(int i=0;i<4;++i)assert(p.sample(1000,0,200)==PoseAction::None);
 assert(p.sample(1000,0,200)==PoseAction::Retry);
}
