#pragma once
#include "first_person_view_policy.hpp"
#include "first_person_dynamic_alignment.hpp"
#include "first_person_body.hpp"
#include "log_settings.hpp"
#include <cstdio>
#include <limits>
namespace visual::firstperson::distanceprobe {
struct Sample {
 bool valid=false,basis=false,eyeKnown=false,first=false,originKnown=false,headKnown=false,chestKnown=false;
 const char* stance="unknown";
 float headDistance=0;
 dango::Vec3 entityOrigin{},camera{};
 int flags=-1,shoulder=-1;
 float speed=-1.f,verticalSpeed=std::numeric_limits<float>::quiet_NaN();
 dango::Vec3 anchor{},chestDelta{},eyeDelta{},localCorrection{},front{},right{};
 viewcompat::Observation view{};
};
// First eligible draw in a real render frame samples live player fields.
 // Do not reuse the previous post-render position for the next render pass.
struct Motion {
 int flags=-1,shoulder=-1;
 std::optional<dango::Vec3> origin;
 float speed=-1.f,verticalSpeed=std::numeric_limits<float>::quiet_NaN();
};
inline Motion sampleMotion(std::uint32_t entity,std::uint32_t handle,std::uint32_t epoch,bool debug){
 struct Cache {std::uint64_t frame=0;std::uint32_t entity=0,handle=0,epoch=0;unsigned generation=0;bool debug=false,valid=false;Motion value;};
 static thread_local Cache cache;
 const auto frame=source_camera::renderBegins.load();const auto generation=cosmeticGeneration.load();
 if(cache.valid&&cache.frame==frame&&cache.entity==entity&&cache.handle==handle&&cache.epoch==epoch&&cache.generation==generation&&cache.debug==debug)return cache.value;
 Motion m{};m.shoulder=probeShoulder.load();
 auto& reader=source_entities::reader;
 const int fo=flagsOffset.load(),oo=originOffset.load();
 std::uint32_t raw=0;
 if(entity&&fo>=0&&std::uint64_t(entity)+unsigned(fo)+4<=0x100000000ull&&source_entities::wire::load(reader,entity+unsigned(fo),raw)&&raw<=0x7fffffffu)m.flags=int(raw);
 dango::Vec3 v{};
 if(entity&&oo>=0&&std::uint64_t(entity)+unsigned(oo)+sizeof(v)<=0x100000000ull&&source_entities::wire::load(reader,entity+unsigned(oo),v)&&dynamic::valid(v))m.origin=v;
 if(debug){
  const int vo=velocityOffset.load();dango::Vec3 velocity{};
  if(entity&&vo>=0&&std::uint64_t(entity)+unsigned(vo)+sizeof(velocity)<=0x100000000ull&&source_entities::wire::load(reader,entity+unsigned(vo),velocity)&&dynamic::valid(velocity)&&dango::length(velocity)<10000.f){m.speed=std::hypot(velocity.x,velocity.y);m.verticalSpeed=velocity.z;}
 }
 cache={frame,entity,handle,epoch,generation,debug,true,m};return m;
}
inline Sample measure(const StudioPose& studio,const dynamic::Rig& rig,const parts::Selection& plan,const Matrix3x4* bones,
 const dango::CameraPose& pose,const Motion& motion,bool needHead,bool debug){
 Sample s{};
 if(!bones||!dynamic::valid(pose.eye))return s;
 s.valid=true;s.camera=pose.eye;s.flags=motion.flags;s.shoulder=motion.shoulder;
 if(motion.origin){s.originKnown=true;s.entityOrigin=*motion.origin;}
 std::optional<bool> shoulder;if(s.shoulder>=0)shoulder=s.shoulder!=0;
 s.view=viewcompat::classify(pose,motion.origin,shoulder);
 if((needHead||debug)&&plan.head>=0&&unsigned(plan.head)<studio.count){
  auto delta=pose.eye-dynamic::location(bones[unsigned(plan.head)]);
  s.headKnown=dynamic::valid(delta);if(s.headKnown)s.headDistance=dango::length(delta);
 }
 if(!debug)return s;
 s.stance=s.flags<0?"unknown":!(s.flags&1)?"airborne":s.flags&2?"crouching":"standing";
 s.speed=motion.speed;s.verticalSpeed=motion.verticalSpeed;
 s.first=s.view.evidence==viewcompat::Mode::First&&s.shoulder==0&&s.view.horizontal<=12.f;
 if(rig.anchor>=0&&unsigned(rig.anchor)<studio.count){
  s.anchor=dynamic::location(bones[unsigned(rig.anchor)]);s.chestDelta=pose.eye-s.anchor;s.chestKnown=dynamic::valid(s.chestDelta);
 }
 s.basis=dynamic::modelBasis(rig,bones,studio.count,s.front,s.right);
 if(s.chestKnown&&s.basis&&rig.knownEye){
  auto worldOffset=dynamic::bodySpace(s.front,s.right,rig.eyeFromAnchor.x,-rig.eyeFromAnchor.y,rig.eyeFromAnchor.z);
  s.eyeDelta=pose.eye-(s.anchor+worldOffset);s.eyeKnown=dynamic::valid(s.eyeDelta);
  if(s.eyeKnown)s.localCorrection=dango::Vec3{dynamic::dot(s.eyeDelta,s.front),dynamic::dot(s.eyeDelta,s.right),s.eyeDelta.z};
 }
 return s;
}
// Bounded support trace, not a frame dump. Info never invokes the recorder.
struct Recorder {
 std::uint64_t lastSample=0;
 std::string lastPath,lastReason;
 int lastPartMask=-1;
 std::uint32_t lastEpoch=0,lastHandle=0xffffffffu;
 void reset(){lastSample=0;lastPath.clear();lastReason.clear();lastPartMask=-1;lastEpoch=0;lastHandle=0xffffffffu;}
 void record(const Sample& s,const StudioPose& studio,const viewpolicy::Decision& d,
  std::uint64_t tick,std::uint32_t epoch,std::uint32_t handle,CompatibilityMode compatibilityMode,const char* path,bool haveApplied,bool headApplied,bool leftArmApplied,bool rightArmApplied,
  dango::Vec3 applied,float yaw){
  if(!logging::periodicDebugEnabled()||!s.valid)return;
  const int mask=(headApplied?1:0)|(leftArmApplied?2:0)|(rightArmApplied?4:0);
  const bool changed=lastEpoch!=epoch||lastHandle!=handle||lastPath!=path||lastReason!=d.reason||lastPartMask!=mask;
  const auto interval=changed?200u:2000u;
  if(lastSample&&tick>=lastSample&&tick-lastSample<interval)return;
  lastSample=tick;lastEpoch=epoch;lastHandle=handle;lastPath=path;lastReason=d.reason;lastPartMask=mask;
  char line[480]{};
  std::snprintf(line,sizeof(line),"FPB_MODEL epoch=%u handle=%u model=%.100s checksum=%u compat=%s path=%s reason=%s parts=%d shoulder=%d xy=%.2f z=%.2f head=%.2f eye=%.2f applied=%d shift=%.2f/%.2f/%.2f yaw=%.3f",
   unsigned(epoch),unsigned(handle),studio.name.c_str(),unsigned(studio.checksum),
   compatibilityLabel(compatibilityMode),path,d.reason,mask,s.shoulder,
   double(s.view.horizontal),double(s.view.eyeHeight),double(s.headKnown?s.headDistance:-1.f),
   double(s.eyeKnown?dango::length(s.eyeDelta):-1.f),int(haveApplied),
   double(applied.x),double(applied.y),double(applied.z),double(yaw));
  diagnostics::queueDebug(line);
 }
};
}
