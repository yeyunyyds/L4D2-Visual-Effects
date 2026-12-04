#pragma once
#include "view_compat.hpp"
#include "first_person_body_config.hpp"
namespace visual::firstperson::presentation {
enum class Path { Native, Full, ReturningHead };
// All enabled compatibility policies use the same presentation pipeline.
// Guess's gate can remain open in ordinary third person, but cosmetics cannot.
inline Path choose(CompatibilityMode mode,viewcompat::Mode committed,bool entering,
                   int shoulder,bool nativeActive) noexcept {
 (void)entering;(void)shoulder;
 if(mode==CompatibilityMode::Off)return nativeActive?Path::Full:Path::Native;
 return committed==viewcompat::Mode::First&&nativeActive?Path::Full:Path::Native;
}
}
