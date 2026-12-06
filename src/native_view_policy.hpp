#pragma once
#include <cstdint>
namespace visual::nativecontext {
struct Agreement {
 uint32_t epoch=0;uint64_t lastFrame=0;unsigned matches=0;bool blocked=false;
 void reset(uint32_t e){if(epoch!=e){*this={};epoch=e;}}
 bool trusted()const{return !blocked&&matches>=24;}
 void observe(uint64_t frame,bool agrees){if(!agrees){blocked=true;return;}if(frame&&frame!=lastFrame){lastFrame=frame;if(matches<24)++matches;}}
};
}
