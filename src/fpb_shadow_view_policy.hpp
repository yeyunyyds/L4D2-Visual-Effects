#pragma once
#include "fpb_test_view_policy.hpp"
#include "fpb_native_view_policy.hpp"
#include "fpb_input_trust.hpp"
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
};
struct Policy {
 viewcompat::TestLatch hybrid;
 viewcompat::NativeLatch rawNative,geometryNative;
 void reset() noexcept {*this=Policy{};}
 Result update(int action,int shoulder,int raw,int player,const Observation& geo,
               bool cameraValid,bool geometryValid,std::uint64_t tick,std::uint32_t epoch) noexcept {
  Result r;
  r.raw=inputtrust::binary(raw)?raw:-1;
  r.guarded=guardedRaw(r.raw,geo,geometryValid);
  r.d=hybrid.update(action,shoulder,geo,geometryValid,tick,epoch);
  r.b=rawNative.update(action,r.raw,player,r.d,geo,cameraValid,tick,epoch);
  r.c=geometryNative.update(action,r.guarded,player,r.d,geo,cameraValid,tick,epoch);
  r.bReason=rawNative.reason;r.cReason=geometryNative.reason;r.dReason=hybrid.reason;
  return r;
 }
};
}
