#pragma once
// Preview-only counters. No engine ABI changes, no allocation on draw callbacks.
#include <atomic>
#include <cstdint>
namespace visual::drawtrace {
enum class Mode:unsigned {Off,Observe,Simulate,ForceNormal};
inline constexpr Mode next(Mode m) noexcept {
 switch(m){case Mode::Off:return Mode::Observe;case Mode::Observe:return Mode::Simulate;
 case Mode::Simulate:return Mode::ForceNormal;default:return Mode::Off;}
}
inline constexpr bool inject(Mode m,bool matched,bool shadow) noexcept {
 return m==Mode::Simulate&&matched&&!shadow;
}
inline std::atomic<Mode> mode{Mode::Off};
inline bool enabled() noexcept{return mode.load(std::memory_order_relaxed)!=Mode::Off;}
inline std::atomic<std::uint32_t> localRenderable{0};
inline std::atomic<int> localIndex{-1};
inline std::atomic<unsigned> engineTotal{0},engineLocal{0},studioTotal{0},studioLocal{0},
 infoFailed{0},decorateLocal{0},gateRejected{0},identityRejected{0},settingsRejected{0},
 cameraRejected{0},ageRejected{0},serialRejected{0},headerRejected{0},shadow{0},
 noBones{0},metadataRejected{0},matrixReadRejected{0},nonfinite{0},ready{0},simulated{0};
inline std::atomic<std::uint32_t> engineLocalRenderable{0},lastHeader{0};
inline std::atomic<unsigned> lastFlags{0};
inline void hit(std::atomic<unsigned>& c) noexcept {
 if(enabled())c.fetch_add(1,std::memory_order_relaxed);
}
}
