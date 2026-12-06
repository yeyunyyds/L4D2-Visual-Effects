#pragma once
#include "native_view_policy.hpp"
#include "native_target_policy.hpp"
#include "module_verification.hpp"
#include "dango/source_entities.hpp"
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <iterator>

namespace visual::nativecontext {
using dango::Vec3;using dango::CameraPose;using dango::GameCameraFrame;
inline std::atomic<uint32_t> image{0};
inline std::atomic<bool> viewProfile{false},modeProfile{false},tankProfile{false};
inline std::atomic<uint64_t> nativeSamples{0},comparisons{0},disagreements{0},secondarySkips{0},fallbacks{0},tankChecks{0},tankHits{0};
inline std::atomic<int> playerMode{-1};
inline std::atomic<uint64_t> playerModeHits{0},playerModeUnknown{0},playerFastFrames{0},anchorChecks{0},anchorNative{0},anchorMismatch{0};
inline std::atomic<bool> anchorProfile{false};
inline std::atomic<const char*> playerModeReason{"not sampled"};
// Count independently rather than allowing the last map-exit observation
// to hide the actual failure distribution. All labels have fixed lifetime.
inline constexpr const char* modeLabels[]={"profile","local slots","local identity/active slot","observer identity","observer","hltv override","input unknown","player unknown","both unknown","raw veto","other"};
inline constexpr const char* inputLabels[]={"profile","global","vtable","rtti","slot-read","invalid","unavailable","redirected","modified-code","both-zero","query-not-called","split-tls","active-slot-zero","mode-guard","query-changed-before-call","native-equal-slots","native-active-slot","query-value","not-sampled","other"};
inline constexpr const char* tankLabels[]={"profile","entry","layout","globals/frame","stamp","origin profile","origin forwarding","origin read","origin bounds","other"};
inline std::array<std::atomic<uint64_t>,std::size(modeLabels)> modeReject{};
inline std::array<std::atomic<uint64_t>,std::size(inputLabels)> inputReasons{};
inline std::array<std::atomic<uint64_t>,std::size(tankLabels)> tankReject{};
inline std::array<std::atomic<uint64_t>,9> cameraEvidence{};
inline std::atomic<uint64_t> modeActionSkipped{0},tankTypePlayer{0},tankTypeDedicated{0},tankIndexRejected{0},anchorNoComparison{0};
template<size_t N> inline void countReason(const char* reason,const char* const(&labels)[N],std::array<std::atomic<uint64_t>,N>& counts){
 for(size_t i=0;i+1<N;++i)if(std::strcmp(reason,labels[i])==0){counts[i].fetch_add(1,std::memory_order_relaxed);return;}
 counts[N-1].fetch_add(1,std::memory_order_relaxed);
}
template<size_t N> inline std::string reasonCounts(const char* const(&labels)[N],const std::array<std::atomic<uint64_t>,N>& counts){
 std::string out;for(size_t i=0;i<N;++i){const auto value=counts[i].load(std::memory_order_relaxed);if(value){if(!out.empty())out+=",";out+=labels[i];out+=":";out+=std::to_string(value);}}return out.empty()?"none":out;
}
inline void recordCameraEvidence(int action,int input,int player,const char* reason){
 if(action==1){++modeActionSkipped;return;}
 countReason(reason,inputLabels,inputReasons);
 if(input>=-1&&input<=1&&player>=-1&&player<=1)++cameraEvidence[unsigned((input+1)*3+player+1)];
}
inline std::string qualificationReport(){
 std::string evidence;for(int i=-1;i<=1;++i)for(int p=-1;p<=1;++p){auto v=cameraEvidence[unsigned((i+1)*3+p+1)].load();if(v){if(!evidence.empty())evidence+=",";evidence+=std::to_string(i)+"/"+std::to_string(p)+":"+std::to_string(v);}}
 return "modeReject={"+reasonCounts(modeLabels,modeReject)+"} inputReason={"+reasonCounts(inputLabels,inputReasons)+"} evidence(input/player)={"+evidence+"} actionSkipped="+std::to_string(modeActionSkipped.load())+" tankReject={"+reasonCounts(tankLabels,tankReject)+"} tankTypes(player/dedicated)="+std::to_string(tankTypePlayer.load())+"/"+std::to_string(tankTypeDedicated.load())+" indexRejected="+std::to_string(tankIndexRejected.load())+" anchorNoComparison="+std::to_string(anchorNoComparison.load());
}
inline std::atomic<const char*> status{"unverified"};
constexpr uint32_t ViewId=0x6df6cc,Access=0x7a5298,ViewOrigin=0x7a52a0,Globals=0x6c49a8;
template<class T> inline bool readAt(uint32_t address,T& out){return source_entities::reader.read(address,&out,sizeof(out));}
template<size_t N> inline bool signature(uint32_t b,uint32_t rva,const uint8_t(&code)[N]){uint8_t got[N]{};return source_entities::reader.read(b+rva,got,N)&&std::memcmp(got,code,N)==0;}
inline bool getter(uint32_t b,uint32_t rva,uint8_t op,uint32_t field){uint8_t code[6]={op,0,0,0,0,0xc3};const auto address=b+field;std::memcpy(code+1,&address,4);return signature(b,rva,code);}
inline void prepare(){
 const auto m=source_camera::clientModule;
 if(!m||m!=GetModuleHandleW(L"client.dll")){image=0;viewProfile=false;modeProfile=false;tankProfile=false;anchorProfile=false;return;}
 const auto b=uint32_t(reinterpret_cast<uintptr_t>(m));
 if(image.load()==b)return;
 image=0;viewProfile=false;modeProfile=false;tankProfile=false;anchorProfile=false;status="profile rejected";
 if(!visual::verifiedModuleFile(m,"4d01ed9fb856d57ce549b8587c386f361083ee581b001295fac0eff4c835d52d")){image=b;return;}
 uint8_t writeId[]={0x89,0x15,0,0,0,0};auto addr=b+ViewId;std::memcpy(writeId+2,&addr,4);
 uint8_t writeAccess[]={0xc6,0x05,0,0,0,0,1};addr=b+Access;std::memcpy(writeAccess+2,&addr,4);
 viewProfile=getter(b,0x1c9e10,0xa1,ViewId)&&getter(b,0x1c9e00,0xa0,Access)&&
 getter(b,0x1c9d90,0xb8,ViewOrigin)&&getter(b,0x1c9da0,0xb8,ViewOrigin+12)&&
 getter(b,0x1c9db0,0xb8,ViewOrigin+24)&&getter(b,0x1c9dc0,0xb8,ViewOrigin+36)&&getter(b,0x1c9dd0,0xb8,ViewOrigin+48)&&
 signature(b,0x1cd03c,writeId)&&signature(b,0x1cd049,writeAccess);
 const uint8_t mode[]={0x55,0x8b,0xec,0x53,0x8b,0x5d,0x08,0x56,0x57,0x8b,0xf9,0x83,0xfb,0xff,0x75,0x19};
 const uint8_t observer[]={0x8b,0x86,0x50,0x14,0,0,0x5e,0xc3};
 const uint8_t localBranch[]={0x85,0xf6,0x74,0x31,0x8b,0x06,0x8b,0x90,0x28,0x04,0,0,0x8b,0xce,0xff,0xd2,0x85,0xc0,0x74,0x2d};
 uint8_t locals[]={0x8b,0x34,0x85,0,0,0,0};addr=b+0x726bd8;std::memcpy(locals+3,&addr,4);
 uint8_t explicitLocal[]={0x8b,0x34,0x9d,0,0,0,0};std::memcpy(explicitLocal+3,&addr,4);
 uint8_t inputCall[]={0x8b,0x0d,0,0,0,0,0x8b,0x01,0x8b,0x50,0x78,0x53,0xff,0xd2};addr=b+0x6e2f04;std::memcpy(inputCall+2,&addr,4);
 const uint8_t thirdCall[]={0x8b,0x07,0x8b,0x90,0xec,0x03,0,0,0x8b,0xcf,0xff,0xd2};
 modeProfile=signature(b,0x640a0,mode)&&signature(b,0x640c0,locals)&&signature(b,0x640c9,explicitLocal)&&signature(b,0x640d0,localBranch)&&signature(b,0x64121,inputCall)&&signature(b,0x64133,thirdCall)&&signature(b,0x63cfb,observer);
 const uint8_t originWrite[]={0xd9,0x9e,0x40,0x18,0,0};
 const uint8_t originReturn[]={0x5f,0x8d,0x86,0x40,0x18,0,0,0x5e,0x5b,0x8b,0xe5,0x5d,0xc3};
 const uint8_t rescueBranch[]={0x56,0x57,0x8b,0xf9,0x80,0xbf,0x43,0x01,0,0,0,0x8d,0x77,0xfc,0x74,0x2a};
 const uint8_t ownOriginTail[]={0x8b,0xcf,0x5f,0x5e,0xe9,0xcd,0xaa,0xfc,0xff};
 const uint8_t parentBranch[]={0x8b,0x91,0xb8,0x18,0,0,0x83,0xfa,0xff,0x74,0x49};
 const uint8_t parentTail[]={0xe9,0x67,0x02,0xe4,0xff};
 const uint8_t teamGetter[]={0x8b,0x81,0xe4,0,0,0,0xc3};
 const uint8_t baseGetter[]={0x8d,0x41,0xfc,0xc3};
 anchorProfile=signature(b,0x63a32,originWrite)&&signature(b,0x63af5,originReturn)&&
 signature(b,0x258c50,rescueBranch)&&signature(b,0x258c8a,ownOriginTail)&&
 signature(b,0x223760,parentBranch)&&signature(b,0x2237b4,parentTail)&&signature(b,0x25cc30,teamGetter);
 tankProfile=false; // published after the shared render frame checks below
 const bool identityCode=signature(b,0x194c0,baseGetter);
 const uint8_t normal[]={0x89,0x9c,0x87,0xa8,0x1b,0,0};
 const uint8_t fast[]={0x89,0x94,0x86,0x74,0x15,0,0};
 tankProfile=identityCode&&signature(b,0x25866a,normal)&&signature(b,0x2527a8,fast);
 image=b;status=viewProfile?"shadow comparison":"view profile rejected";
 source_camera::log(std::string("Native context profiles: view=")+(viewProfile?"verified":"rejected")+" player-mode="+(modeProfile?"verified":"rejected")+" tank-frame="+(tankProfile?"verified":"rejected")+" tank-anchor="+(anchorProfile?"verified":"rejected"));
}
inline bool finite(Vec3 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
inline float dot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline bool unit(Vec3 v){return finite(v)&&std::abs(dot(v,v)-1.f)<.03f;}
inline bool validPose(const CameraPose& p){return finite(p.eye)&&std::abs(p.eye.x)<1000000&&std::abs(p.eye.y)<1000000&&std::abs(p.eye.z)<1000000&&unit(p.forward)&&unit(p.right)&&unit(p.up)&&std::abs(dot(p.forward,p.right))<.03f&&std::abs(dot(p.forward,p.up))<.03f&&std::abs(dot(p.right,p.up))<.03f;}
inline bool agrees(const CameraPose&a,const CameraPose&b){return dango::length(a.eye-b.eye)<2.f&&dot(a.forward,b.forward)>.995f&&dot(a.right,b.right)>.995f&&dot(a.up,b.up)>.995f;}
struct NativeView {int id=-2;CameraPose pose{};};
inline bool readView(NativeView& out){
 const auto b=image.load();if(!b||!viewProfile||!source_camera::originalRenderDepth)return false;
 uint8_t first=0,last=0;int id=-2,again=-2;std::array<Vec3,5> vectors{};
 if(!readAt(b+Access,first)||first!=1||!readAt(b+ViewId,id)||id<0||id>7||!readAt(b+ViewOrigin,vectors)||!readAt(b+ViewId,again)||!readAt(b+Access,last)||last!=1||id!=again)return false;
 out.id=id;out.pose={vectors[0],vectors[2],vectors[3],vectors[4]};return validPose(out.pose);
}
struct DrawSample {bool camera=false,secondary=false,native=false;};
inline DrawSample sample(uint32_t epoch,GameCameraFrame& frame,CameraPose& pose){
 static thread_local Agreement policy;
 if(policy.epoch!=epoch){policy.reset(epoch);if(viewProfile)status="shadow comparison";}
 const auto legacy=[&](){++fallbacks;return source_camera::sampleDuringDraw(frame,&pose)&&frame.epoch==epoch;};
 if(policy.blocked)return {legacy(),false,false};
 NativeView v;if(!readView(v))return {legacy(),false,false};
 if(v.id!=0){if(policy.trusted()){++secondarySkips;return {false,true,false};}return {legacy(),false,false};}
 const auto token=source_camera::renderBegins.load(std::memory_order_relaxed);
 if(!policy.trusted()||token%16==0){
  if(!legacy())return {};
  ++comparisons;const bool same=agrees(v.pose,pose);if(!same)++disagreements;
  policy.observe(token,same);status=policy.blocked?"fallback: native mismatch":policy.trusted()?"native view qualified":"shadow comparison";
  return {true,false,false};
 }
 frame={};frame.active=1;frame.epoch=epoch;frame.tick=GetTickCount64();pose=v.pose;++nativeSamples;return {true,false,true};
}
// Local, living, non-observer subset of the verified GetPlayerRenderMode semantics.
// No new game calls: existing checked Input/player results remain authoritative.
inline std::string report(){return std::string(status.load())+" native="+std::to_string(nativeSamples.load())+" compared="+std::to_string(comparisons.load())+" mismatches="+std::to_string(disagreements.load())+" secondary="+std::to_string(secondarySkips.load())+" fallback="+std::to_string(fallbacks.load())+" playerMode="+std::to_string(playerMode.load())+" modeReason="+playerModeReason.load()+" modeHits="+std::to_string(playerModeHits.load())+"/"+std::to_string(playerModeUnknown.load())+" fastMode="+std::to_string(playerFastFrames.load())+" tank="+std::to_string(tankHits.load())+"/"+std::to_string(tankChecks.load())+" anchor="+std::to_string(anchorNative.load())+"/"+std::to_string(anchorChecks.load())+" anchorMismatch="+std::to_string(anchorMismatch.load())+" "+qualificationReport();}
inline int observePlayerMode(uint32_t entity,int input,int player,bool rawVeto,int activeSlot=-1){
 const auto reject=[](const char* reason){playerMode=-1;playerModeReason=reason;++playerModeUnknown;countReason(reason,modeLabels,modeReject);return -1;};
 const auto b=image.load();if(!b||!modeProfile||!entity)return reject("profile");
 std::array<uint32_t,2> local{};int observer=-1;uint8_t special=0,hltv=0;uint32_t vt=0,observerFn=0;
 if(!readAt(b+0x726bd8,local))return reject("local slots");
 const bool localMatch=activeSlot>=0&&activeSlot<2?local[unsigned(activeSlot)]==entity:
    ((local[0]==entity&&(!local[1]||local[1]==entity))||(local[1]==entity&&!local[0]));
 if(!localMatch)return reject("local identity/active slot");
 if(!readAt(entity,vt)||vt!=b+0x5b649c||!readAt(vt+0x428,observerFn)||observerFn!=b+0x63cd0||
    !readAt(entity+0x1450,observer)||!readAt(entity+0x1688,special)||!readAt(b+0x735e39,hltv))return reject("observer identity");
 const auto result=localRenderMode(true,observer,special!=0&&hltv!=0,input,player,rawVeto);
 if(result<0){
  if(observer!=0)return reject("observer");
  if(special&&hltv)return reject("hltv override");
  if(rawVeto)return reject("raw veto");
  if(input<0&&player<0)return reject("both unknown");
  if(input<0)return reject("input unknown");
  if(player<0)return reject("player unknown");
  return reject("other");
 }
 playerMode=result;playerModeReason="verified local render mode";++playerModeHits;return result;
}
// Validate both subobjects, RTTI locators, and the shared live function
// slots. No guess based on a class name or a single matching method.
inline TankLayout verifiedTankLayout(uint32_t entity){
 const auto b=image.load();if(!b||!tankProfile||!entity)return TankLayout::Unknown;
 uint32_t primary=0,secondary=0,pc=0,sc=0,draw=0,origin=0,base=0,team=0;
 if(!readAt(entity,primary)||!readAt(entity+4,secondary)||primary<b+4||secondary<b+4)return TankLayout::Unknown;
 if((primary!=b+0x5b649c&&primary!=b+0x60cd9c)||(secondary!=b+0x5b63e4&&secondary!=b+0x60cce4))return TankLayout::Unknown;
 if(!readAt(primary-4,pc)||!readAt(secondary-4,sc)||pc<b||sc<b)return TankLayout::Unknown;
 const auto layout=tankLayout(primary-b,secondary-b,pc-b,sc-b);
 if(layout==TankLayout::Unknown||!readAt(secondary+9*4,draw)||draw!=b+0x258630||
    !readAt(secondary+4,origin)||origin!=b+0x258c50||
    !readAt(secondary,base)||base!=b+0x194c0||!readAt(primary+0x13c,team)||team!=b+0x25cc30)return TankLayout::Unknown;
 return layout;
}
// Both normal and batched rendering set the same per-slot frame marker.
// Current frame eligibility, not proof of final pixel visibility.
inline int tankRendered(uint32_t entity,unsigned index,unsigned serial){
 const auto reject=[](const char* why){countReason(why,tankLabels,tankReject);return -1;};
 const auto b=image.load();if(!b||!tankProfile||!source_entities::list)return reject("profile");
 source_entities::wire::Entry e{};const auto entries=uint32_t(int64_t(reinterpret_cast<uintptr_t>(source_entities::list))+source_entities::profile::EntryBaseDelta);
 if(index>=source_entities::profile::MaxNetworked||!readAt(entries+index*sizeof(e),e)||e.entity!=entity||e.serial!=serial)return reject("entry");
 const auto layout=verifiedTankLayout(entity);if(layout==TankLayout::Unknown)return reject("layout");
 if(layout==TankLayout::Tank)++tankTypeDedicated;else ++tankTypePlayer;
 uint32_t globals=0;int frame=0;std::array<int,2> stamps{};
 if(!readAt(b+Globals,globals)||!globals||!readAt(globals+4,frame)||frame<=0)return reject("globals/frame");
 if(!readAt(entity+0x1bac,stamps))return reject("stamp");
 ++tankChecks;const bool seen=stamps[0]==frame||stamps[1]==frame;if(seen)++tankHits;return seen?1:0;
}
// C_TerrorPlayer GetRenderOrigin forwards to rescue for a survivor,
// then can forward through the entity handle at renderable+0x18b8.
// Accept only the verified team-3, no-parent subset. Never call game
// functions to populate a potentially stale cache. Same-frame comparison
// and existing fallback remain mandatory.
inline bool tankAnchor(uint32_t entity,Vec3& out){
 const auto fail=[](const char* why){countReason(why,tankLabels,tankReject);return false;};
 if(!anchorProfile||verifiedTankLayout(entity)==TankLayout::Unknown)return fail("origin profile");
 int team=0;uint32_t parent=0;
 if(!readAt(entity+0xe4,team)||!readAt(entity+0x18bc,parent))return fail("origin read");
 if(!ownTankOrigin(team,parent))return fail("origin forwarding");
 if(!readAt(entity+0x1844,out)||!finite(out))return fail("origin read");
 return true;
}
}
