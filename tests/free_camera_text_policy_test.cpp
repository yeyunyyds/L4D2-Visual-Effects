#include "free_camera_text_policy.hpp"
#include "free_camera_external_policy.hpp"
#include <cassert>
using namespace visual::freecamera;
int main(){
 textinput::Gate g;
 assert(!g.update(true,textinput::Focus::Other,false));
 assert(g.update(true,textinput::Focus::Text,false));
 assert(g.update(true,textinput::Focus::Other,true));
 assert(!g.update(true,textinput::Focus::Other,false));
 assert(g.update(true,textinput::Focus::Text,true));
 assert(!g.update(false,textinput::Focus::Text,true));
 external::Policy p;p.allow(true,1000);p.request(true,1000);p.setPose(1001);
 p.setTextBlocked(true,5000);p.setPose(13000);p.advance(13000);
 assert(p.select(13000)==external::Owner::Native&&p.remainingMs(13000)==6000);
 p.setTextBlocked(false,13000);p.advance(18999);assert(!p.on);
 p.advance(19000);assert(p.select(19000)==external::Owner::External);
 p.nativeOnInput=true;p.externalWasDriving=true;
 p.setTextBlocked(true,19001);p.setPose(22000);p.advance(22000);
 assert(p.select(22000)==external::Owner::External&&p.on);
 p.setTextBlocked(false,23000);assert(p.select(23000)==external::Owner::External);
 p.noteInput(23001,true);assert(!p.on);
 p.toggle(23002);p.setTextBlocked(true,24000);p.setPose(30000);
 assert(p.select(30000)==external::Owner::User);
 p.setTextBlocked(false,30000);assert(p.select(30000)==external::Owner::User);
 p.advance(32002);assert(p.select(32002)==external::Owner::External);
 p.setTextBlocked(true,32003);assert(p.expire(45001)&&!p.on);
}
