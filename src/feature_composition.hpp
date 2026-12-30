#pragma once
#include "hud_runtime.hpp"
#include "visual_menu_policy.hpp"
#include "modules/tank_module.hpp"
#include "modules/rock_module.hpp"
#include "modules/first_person_body_module.hpp"
#include "modules/free_camera_module.hpp"
#include "first_person_shadow.hpp"
namespace visual::features {
inline modules::Host& host(){static modules::Host instance;return instance;}
inline void prepareRender(){
 host().prepare();
}
inline void publishBodyDecorator(){
 // The frame plan owns cosmetic permissions. Native/world-only views bypass all FPB Studio work.
 render::studioDecorator=firstperson::effectiveEnabled()&&firstperson::frameDrawPath.load()!=firstperson::presentation::Path::Native?
  &firstpersonfeature::drawStudio:nullptr;
 }
inline void publishObservers(){
 // Tank is the only retained model observer. Game-frame demand selects the
 // callbacks; the hot draw path no longer walks the generic module list.
 const bool active=tankfeature::active()&&tank::hasObserverTargets();
 render::setEngineObservation(active&&!tank::nativeAnchorsReady.load());
 render::modelObserver=active&&render::engineObserverBound.load()?&tank::observeModel:nullptr;
 render::studioObserver=active?&tank::observeStudio:nullptr;
}
inline void finishRender(){firstperson::shadow::sync(firstperson::effectiveEnabled()&&std::atomic_load(&firstperson::options)->suppressShadow);publishBodyDecorator();publishObservers();}
inline void disconnectRender(){firstperson::shadow::sync(false);render::modelObserver=nullptr;render::studioObserver=nullptr;render::studioDecorator=nullptr;}
inline void install(){
 auto& h=host();
 // Only core features; legacy deformation/stretch settings have no runtime consumers.
 h.add(tankfeature::create());
 h.add(rockfeature::create());
 h.add(firstpersonfeature::create());
 h.add(freecamerafeature::create());
 h.freeze();
 // Source Studio remains shared infrastructure, with a generic render callback.
 render::studioDecorator=nullptr; // FPB default off.
 hudruntime::configureModules(h);
 hudruntime::hud.configureNavigation(visual::menu::opensChild);
 hudruntime::configurePollDemand(+[]{return tankfeature::active()||rockruntime::active()||freecamera::requested.load()||freecamera::externalSession.load()||freecamera::f6Binding.load();});
 hudruntime::hud.configureOverlay([] {return host().needsNativeOverlay();},[](float w,float h){host().drawNativeOverlay(w,h);});
 hudruntime::hud.configureAddon([](std::uintptr_t page,float w,float h,bool focused){host().preview(page,w,h,focused);},[](std::uintptr_t page){return host().previewKeys(page);});
 hudruntime::hud.configureAdjustment([](std::uintptr_t page,int delta){return host().adjust(page,delta);});
}
}
