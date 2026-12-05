#pragma once
#include "fpb_test_view_policy.hpp"
#include "fpb_native_view_policy.hpp"
#include "fpb_input_trust.hpp"
#include <array>
namespace visual::firstperson::shadowview {
using viewcompat::Mode;
using viewcompat::Observation;
// This is a hypothesis only. A clear independent third-person observation
// vetoes first; raw zero needs near-eye geometry. Neither is production authority.
inline int guardedRaw(int raw,const Observation& geo,bool valid) noexcept {
 if(raw==1)return 1;
 if(!valid)return -1;
 if(geo.evidence==Mode::Third)return 1;
 return raw==0&&geo.evidence==Mode::First?0:-1;
}
struct Result {
 Mode b=Mode::Unknown,c=Mode::Unknown,d=Mode::Unknown;
 viewcompat::NativeReason bReason=viewcompat::NativeReason::Unknown,cReason=viewcompat::NativeReason::Unknown;
 viewcompat::TestReason dReason=viewcompat::TestReason::Unverified;
 int raw=-1,guarded=-1;
 std::array<Mode,2> bSlot{Mode::Unknown,Mode::Unknown},cSlot{Mode::Unknown,Mode::Unknown};
};
struct Policy {
 viewcompat::TestLatch hybrid;
 viewcompat::NativeLatch rawNative,geometryNative;
 std::array<viewcompat::NativeLatch,2> rawSlot,geometrySlot;
 void reset() noexcept {*this=Policy{};}
 Result update(int action,int shoulder,int raw,int player,const Observation& geo,
               bool cameraValid,bool geometryValid,std::uint64_t tick,std::uint32_t epoch,
               int slot0=-1,int slot1=-1) noexcept {
  Result r;
  r.raw=inputtrust::binary(raw)?raw:-1;
  r.guarded=guardedRaw(r.raw,geo,geometryValid);
  r.d=hybrid.update(action,shoulder,geo,geometryValid,tick,epoch,true);
  r.b=rawNative.update(action,r.raw,player,r.d,geo,cameraValid,tick,epoch);
  r.c=geometryNative.update(action,r.guarded,player,r.d,geo,cameraValid,tick,epoch);
  r.bReason=rawNative.reason;r.cReason=geometryNative.reason;r.dReason=hybrid.reason;
  // Counterfactual results for each possible slot; do not infer active TLS.
  const std::array<int,2> slots{slot0,slot1};
  for(unsigned i=0;i<slots.size();++i){
   const int v=inputtrust::binary(slots[i])?slots[i]:-1;
   r.bSlot[i]=rawSlot[i].update(action,v,player,r.d,geo,cameraValid,tick,epoch);
   r.cSlot[i]=geometrySlot[i].update(action,guardedRaw(v,geo,geometryValid),player,r.d,geo,cameraValid,tick,epoch);
  }
  return r;
 }
};
}
