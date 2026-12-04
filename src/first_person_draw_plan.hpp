#pragma once
#include "view_compat.hpp"
#include "first_person_body_config.hpp"
namespace visual::firstperson::presentation {
// Geometry and model rig quality cannot revoke a committed first-person view.
// A provisional returning view may only modify existing native main-view draws.
enum class Path { Native, Full, ReturningHead };
inline Path choose(CompatibilityMode mode,viewcompat::Mode committed,bool entering,
                   int shoulder,bool nativeActive) noexcept {
 if(mode==CompatibilityMode::Off)return nativeActive?Path::Full:Path::Native;
 if(mode==CompatibilityMode::Test)return committed==viewcompat::Mode::First&&nativeActive?Path::Full:Path::Native;
 if(mode==CompatibilityMode::Loose)return nativeActive&&committed==viewcompat::Mode::First?Path::Full:Path::Native;
 if(committed==viewcompat::Mode::First&&shoulder!=1&&nativeActive)return Path::Full;
 if(entering&&shoulder==0)return Path::ReturningHead;
 return Path::Native;
}
}
