#pragma once
#include <cstdint>
namespace visual::firstperson::recovery {
// Game-frame owned, no engine calls, no settings mutation. Interruption
// clears only the timer; a successful recognition re-arms the single retry.
enum class Action { None, Reset, Suspend };
struct Policy {
 static constexpr std::uint64_t DelayMs=5000, HealthyPollMs=1000, MaxGapMs=250;
 std::uint32_t epoch=0;
 std::uint64_t since=0,last=0,nextCheck=0;
 bool timing=false,attempted=false,suspended=false;
 bool beginEpoch(std::uint32_t value) noexcept {
  if(epoch==value)return false;
  *this=Policy{};epoch=value;return true;
 }
 void interrupt() noexcept {timing=false;since=last=nextCheck=0;}
 bool due(std::uint64_t now) noexcept {
  if(suspended)return false;
  if(timing)return true;
  if(nextCheck&&now<nextCheck&&nextCheck-now<=HealthyPollMs)return false;
  nextCheck=now+HealthyPollMs;return true;
 }
 Action sample(std::uint64_t now,bool recognized,bool first) noexcept {
  if(suspended)return Action::None;
  if(recognized){attempted=false;interrupt();nextCheck=now+HealthyPollMs;return Action::None;}
  if(!first){interrupt();nextCheck=now+HealthyPollMs;return Action::None;}
  if(!timing||now<last||now-last>MaxGapMs){timing=true;since=last=now;return Action::None;}
  last=now;
  if(now-since<DelayMs)return Action::None;
  interrupt();
  if(!attempted){attempted=true;return Action::Reset;}
  suspended=true;return Action::Suspend;
 }
};
}
