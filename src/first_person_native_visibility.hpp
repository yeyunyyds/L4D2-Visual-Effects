#pragma once
// Restrict the reversible local DrawModel byte patch to views that need it.
// Normal third-person/unknown views return ownership to the game itself.
#include "free_camera_body_policy.hpp"
#include "first_person_body_config.hpp"
#include "view_compat.hpp"
namespace visual::firstperson::visibility {
inline bool allowNativeGate(freecamerabody::Mode cameraMode,
                            CompatibilityMode compatibilityMode,
                            viewcompat::Mode committedView,
                            int nativeShoulder) noexcept {
 if(cameraMode==freecamerabody::Mode::NativeThirdPerson)return false;
 // Visual-owned detached camera deliberately exposes the world-anchored body.
 if(cameraMode==freecamerabody::Mode::WorldAnchored)return true;
 // Loose reproduces b81d8ec4's persistent gate in ordinary game views.
 if(compatibilityMode==CompatibilityMode::Loose)return true;
 if(compatibilityMode==CompatibilityMode::Test)return committedView==viewcompat::Mode::First;
 // Explicit native shoulder view always belongs to the game in strict/off.
 if(nativeShoulder==1)return false;
 // Optional compatibility avoids opening the branch until first person
 // has been positively committed, rather than keeping it open everywhere.
 if(compatibilityMode==CompatibilityMode::Strict)return committedView==viewcompat::Mode::First;
 return true;
}
inline bool allowLooseCosmetics(viewcompat::Mode committedView) noexcept {
 return committedView==viewcompat::Mode::First;
}
} // namespace visual::firstperson::visibility
