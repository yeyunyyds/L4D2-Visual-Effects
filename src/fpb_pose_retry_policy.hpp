#pragma once
#include <cstdint>
namespace visual::firstperson::recovery {
enum class PoseAction { None, Retry, Exhausted };
struct PoseRetry {
 static constexpr std::uint64_t WindowMs=1000, MaxWindowMs=2000, FailureMs=5000, HealthyMs=5000;
 std::uint64_t badMs=0,goodMs=0;
 bool attempted=false,reported=false;
 void interrupt() noexcept {badMs=goodMs=0;}
 PoseAction sample(std::uint64_t elapsed,std::uint64_t valid,std::uint64_t invalid) noexcept {
  if(elapsed<WindowMs||elapsed>MaxWindowMs){interrupt();return PoseAction::None;}
  if(valid&&!invalid){
   badMs=0;goodMs+=elapsed;
   if(goodMs>=HealthyMs){attempted=reported=false;goodMs=HealthyMs;}
   return PoseAction::None;
  }
  goodMs=0;
  if(!invalid||valid){badMs=0;return PoseAction::None;}
  if(badMs<FailureMs)badMs+=elapsed;
  if(badMs<FailureMs)return PoseAction::None;
  if(!attempted){attempted=true;badMs=0;return PoseAction::Retry;}
  if(!reported){reported=true;return PoseAction::Exhausted;}
  return PoseAction::None;
 }
};
}
