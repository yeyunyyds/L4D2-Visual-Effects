#pragma once
#include "free_camera_body_policy.hpp"
#include "first_person_body_config.hpp"
#include "view_compat.hpp"
namespace visual::firstperson::visibility {
inline bool allowNativeGate(freecamerabody::Mode cameraMode,
                            CompatibilityMode compatibilityMode,
                            viewcompat::Mode committedView,
                            int nativeShoulder,bool actionBlocked=false) noexcept {
 if(cameraMode==freecamerabody::Mode::NativeThirdPerson)return false;
 if(cameraMode==freecamerabody::Mode::WorldAnchored)return true;
 if(compatibilityMode==CompatibilityMode::Guess)return !actionBlocked;
 if(compositePolicy(compatibilityMode))return committedView==viewcompat::Mode::First;
 // Preserve Off: it still respects an explicitly active native shoulder.
 return nativeShoulder!=1;
}
inline bool allowLooseCosmetics(viewcompat::Mode committedView) noexcept {
 return committedView==viewcompat::Mode::First;
}
}
