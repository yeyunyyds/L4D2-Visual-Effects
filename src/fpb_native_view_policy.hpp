#pragma once
#include "view_compat.hpp"
namespace visual::viewcompat {
enum class NativeReason { Unknown, Action, Input, Player, Confirming, BothFirst, Fallback, ReturningFallback, RawVeto, RawReturning };
// Two verified zero predicates retain direct native authority.
inline bool shoulderRevokesFallback(bool edge,bool firstOwned,int input,int player) noexcept {
 return edge&&firstOwned&&!(input==0&&player==0);
}
inline const char* nativeLabel(NativeReason r) noexcept {
 switch(r){case NativeReason::Action:return "action";case NativeReason::Input:return "input";case NativeReason::Player:return "player";
 case NativeReason::Confirming:return "confirming";case NativeReason::BothFirst:return "both-first";
 case NativeReason::RawVeto:return "raw-veto";case NativeReason::RawReturning:return "raw-returning";
 case NativeReason::Fallback:return "hybrid-fallback";case NativeReason::ReturningFallback:return "returning-fallback";default:return "unknown";}
}
// Positive evidence overrides unavailable peers. Only two valid zeros
// may confirm native first person. A loss of a signal during a known
// external transition must not immediately re-enable a shoulder lock.
struct NativeLatch {
 CameraLatch confirmation;
 Mode committed=Mode::Unknown;
 NativeReason reason=NativeReason::Unknown;
 bool externalHold=false,rawHold=false,centered=false;
 std::uint64_t centerSince=0,lastTick=0;
 std::uint32_t epoch=0;
 void reset() noexcept {*this=NativeLatch{};}
 Mode revokeFallback() noexcept {
  confirmation.reset();centered=false;
  reason=externalHold?NativeReason::ReturningFallback:rawHold?NativeReason::RawReturning:NativeReason::Fallback;
  return committed=(externalHold||rawHold)?Mode::Third:Mode::Unknown;
 }
 Mode external(NativeReason why,std::uint64_t tick,std::uint32_t e) noexcept {
  if(e!=epoch||tick<lastTick)reset();
  epoch=e;lastTick=tick;externalHold=true;rawHold=false;centered=false;
  confirmation.reset();reason=why;return committed=Mode::Third;
 }
 // Raw evidence only revokes cosmetics; never acquires native external authority.
 Mode revokeRaw(std::uint64_t tick,std::uint32_t e) noexcept {
  if(e!=epoch||tick<lastTick)reset();
  epoch=e;lastTick=tick;rawHold=true;centered=false;confirmation.reset();
  reason=NativeReason::RawVeto;return committed=Mode::Third;
 }
 Mode update(int action,int input,int player,Mode hybrid,const Observation& geo,bool valid,
             std::uint64_t tick,std::uint32_t e,bool rawVeto=false) noexcept {
  if(e!=epoch||tick<lastTick)reset();
  else if(lastTick&&tick-lastTick>1000){confirmation.reset();centered=false;committed=Mode::Unknown;}
  epoch=e;lastTick=tick;
  if(action==1)return external(NativeReason::Action,tick,e);
  if(player==1)return external(NativeReason::Player,tick,e);
  if(input==1)return external(NativeReason::Input,tick,e);
  if(input==-1&&rawVeto)return revokeRaw(tick,e);
  if(!valid){confirmation.reset();centered=false;reason=NativeReason::Unknown;return committed=Mode::Unknown;}
  if(input==0&&player==0){
   const auto result=confirmation.update(Mode::First,tick,e);
   reason=result==Mode::First?NativeReason::BothFirst:NativeReason::Confirming;
   if(result==Mode::First){externalHold=false;rawHold=false;centered=false;return committed=Mode::First;}
   return committed=(externalHold||rawHold)?Mode::Third:Mode::Unknown;
  }
  confirmation.reset();
  if(externalHold||rawHold){
   reason=externalHold?NativeReason::ReturningFallback:NativeReason::RawReturning;
   // A raw veto must be followed by fresh first geometry. Warm Hybrid's
   // old First latch is not sufficient. Count this window concurrently,
   // not as a second delay after Hybrid's own confirmation.
   const bool freshFirst=geo.evidence==Mode::First&&action!=1;
   const bool eligible=freshFirst&&(!externalHold||(hybrid==Mode::First&&geo.horizontal<=2.5f));
   if(!eligible){centered=false;return committed=Mode::Third;}
   if(!centered){centered=true;centerSince=tick;return committed=Mode::Third;}
   if(tick-centerSince<96||hybrid!=Mode::First)return committed=Mode::Third;
   externalHold=false;rawHold=false;centered=false;
  }
  reason=NativeReason::Fallback;
  return committed=hybrid;
 }
};
}
