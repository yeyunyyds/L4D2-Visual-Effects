#pragma once
#include "view_compat.hpp"
namespace visual::viewcompat {
enum class TestReason { Unverified, Action, Returning, ShoulderLock, Geometry };
inline const char* testLabel(TestReason reason) noexcept {
 switch(reason){case TestReason::Action:return "action-lock";case TestReason::Returning:return "returning";case TestReason::ShoulderLock:return "shoulder-first-lock";case TestReason::Geometry:return "geometry";default:return "unverified";}
}
// Action 1 is the only externally viewed action established by our logs.
// Unknown nonzero values and failed reads never authorize the shoulder lock.
struct TestLatch {
 CameraLatch geometry;
 Mode committed=Mode::Unknown;
 TestReason reason=TestReason::Unverified;
 bool actionSeen=false,returnPending=false,entering=false,centered=false;
 std::uint64_t centerSince=0,lastTick=0;
 std::uint32_t epoch=0;
 void reset() noexcept {*this=TestLatch{};}
 Mode forceAction(std::uint64_t tick,std::uint32_t e) noexcept {
  if(epoch!=e)reset();
  epoch=e;lastTick=tick;actionSeen=true;returnPending=true;centered=false;entering=false;
  geometry.reset();reason=TestReason::Action;return committed=Mode::Third;
 }
 Mode update(int action,int shoulder,const Observation& geo,bool valid,
             std::uint64_t tick,std::uint32_t e) noexcept {
  if(epoch!=e||tick<lastTick)reset();
  else if(lastTick&&tick-lastTick>1000){
   // A pause may interrupt the observation window, but must not erase an
   // outstanding action return and permit an immediate shoulder lock.
   geometry.reset();centered=false;
   if(!returnPending)committed=Mode::Unknown;
  }
  epoch=e;lastTick=tick;entering=false;
  if(action==1)return forceAction(tick,e);
  if(returnPending){
   reason=TestReason::Returning;actionSeen=false;
   const bool centeredEye=valid&&action==0&&geo.evidence==Mode::First&&geo.horizontal<=2.5f;
   if(!centeredEye){centered=false;return committed=Mode::Third;}
   if(!centered){centered=true;centerSince=tick;return committed=Mode::Third;}
   if(tick-centerSince<96)return committed=Mode::Third;
   returnPending=false;centered=false;geometry.reset();
   geometry.committed=geometry.candidate=Mode::First;geometry.epoch=e;geometry.lastTick=tick;
  }
  if(valid&&action==0&&shoulder==0){
   reason=TestReason::ShoulderLock;
   geometry.committed=geometry.candidate=Mode::First;geometry.epoch=e;geometry.lastTick=tick;geometry.unknownSince=0;
   return committed=Mode::First;
  }
  reason=valid?TestReason::Geometry:TestReason::Unverified;
  committed=geometry.update(valid?geo.evidence:Mode::Unknown,tick,e);
  entering=committed!=Mode::First&&geometry.candidate==Mode::First&&valid&&geo.evidence==Mode::First;
  return committed;
 }
};
}
