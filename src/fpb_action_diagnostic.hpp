#pragma once
// Passive, diagnostic-build-only observation. No new game hooks or writes.
// Never execute an unresolved game getter or use candidate values for rendering.
#include "first_person_body_effects.hpp"
#include "first_person_native_probe_policy.hpp"
#include "plugin_lifetime.hpp"
#include <array>
#include <mutex>
#include <limits>
namespace visual::firstperson::actiondiag {
constexpr std::uint32_t GetterRva=0xf670;
constexpr std::size_t fieldCount=13;
inline constexpr const char* names[fieldCount]={
 "m_iCurrentUseAction","m_useActionTarget","m_useActionOwner","m_TimeForceExternalView",
 "m_flProgressBarStartTime","m_iProgressBarDuration","m_flSimulationTime","m_nTickBase",
 "m_iObserverMode","m_hObserverTarget","m_bDrawPlayer","m_bIsInThirdPerson","m_vecOrigin"};
struct Schema {
 std::uint32_t epoch=0,handle=0xffffffffu,base=0,image=0;
 std::uint64_t generation=0;
 bool nativeSignature=false;
 std::array<int,fieldCount> offsets{},types{};
};
inline std::shared_ptr<const Schema> schema;
struct Row {char text[1152]{};};
inline std::array<Row,4096> queue;
inline std::mutex queueMutex;
inline unsigned used=0;
inline std::atomic<unsigned> dropped{0};
inline void enqueue(const Row& row) noexcept {
 if(!queueMutex.try_lock()){++dropped;return;}
 if(used<queue.size())queue[used++]=row;else ++dropped;
 queueMutex.unlock();
}
inline void flush(bool final) noexcept {try{
 static std::uint64_t next=0;
 auto now=GetTickCount64();if(!final&&now<next)return;next=now+1000;
 std::vector<Row> out;
 {std::lock_guard<std::mutex> lock(queueMutex);out.assign(queue.begin(),queue.begin()+used);used=0;}
 std::string batch;
 for(const auto& r:out){batch+=r.text;batch+='\n';if(batch.size()>24000){source_camera::log(batch);batch.clear();}}
 if(!batch.empty())source_camera::log(batch);
 auto lost=dropped.exchange(0);if(lost)source_camera::log("FPB_ACTION overflow="+std::to_string(lost));
 }catch(...){}}
inline std::string hex(const std::uint8_t* p,std::size_t n){
 static constexpr char digits[]="0123456789abcdef";std::string out;out.reserve(n*2);
 for(std::size_t i=0;i<n;++i){out+=digits[p[i]>>4];out+=digits[p[i]&15];}return out;
}
inline void dump(std::uint32_t base,std::uint32_t rva,unsigned size,const char* label){
 std::array<std::uint8_t,256> bytes{};
 if(size<=bytes.size()&&std::uint64_t(rva)+size<=source_camera::ClientImageSize&&source_entities::reader.read(base+rva,bytes.data(),size))
  source_camera::log(std::string("FPB_ACTION_CODE ")+label+" rva="+std::to_string(rva)+" hex="+hex(bytes.data(),size));
}
inline bool identity(const Schema& s){
 if(!s.base||s.handle==0xffffffffu||s.epoch!=currentEpoch.load()||s.handle!=currentHandle.load()||
    s.base!=localBase.load()||!validatedLocal.load()||!source_entities::list)return false;
 const auto entries=std::uint32_t(std::int64_t(std::uintptr_t(source_entities::list))+source_entities::profile::EntryBaseDelta);
 source_entities::wire::Entry e{};
 return source_entities::wire::load(source_entities::reader,entries+(s.handle&4095u)*sizeof(e),e)&&e.entity==s.base&&e.serial==(s.handle>>12);
}
inline void refresh(const dango::GameCameraFrame& f){
 auto prior=std::atomic_load(&schema);
 if(!f.active||!validatedLocal.load()||!localBase.load()){if(prior)std::atomic_store(&schema,std::shared_ptr<const Schema>{});return;}
 auto image=std::uint32_t(std::uintptr_t(source_camera::clientModule));
 if(prior&&prior->epoch==f.epoch&&prior->base==localBase.load()&&prior->handle==currentHandle.load()&&prior->generation==source_entities::classSchemaGeneration&&prior->image==image)return;
 auto next=std::make_shared<Schema>();next->offsets.fill(-1);next->types.fill(-1);
 next->epoch=f.epoch;next->base=localBase.load();next->handle=currentHandle.load();next->image=image;next->generation=source_entities::classSchemaGeneration;
 if(!identity(*next))return;
 auto local=std::atomic_load(&source_entities::localSnapshot);int id=-1;
 for(const auto& r:local->records)if(r.handle==next->handle){id=r.classId;break;}
 bool found=false;
 for(const auto& c:source_entities::classes)if(c.second.name=="CTerrorPlayer"&&c.second.id==id&&c.second.schema){
  found=true;
  source_entities::wire::ClientClass cls{};
  if(source_entities::wire::load(source_entities::reader,c.first,cls)&&cls.table){
   for(const auto& hint:source_entities::wire::combatSchemaHints(source_entities::reader,cls.table))
    source_camera::log("FPB_ACTION_SCHEMA_HINT "+hint);
  }
  for(unsigned i=0;i<fieldCount;++i){auto it=c.second.fields.find(names[i]);if(it!=c.second.fields.end()&&it->second.offset<=65524u){next->offsets[i]=int(it->second.offset);next->types[i]=it->second.type;}}
  break;
 }
 if(!found)return;
 auto module=source_camera::clientModule;
 bool verified=module&&GetModuleHandleW(L"client.dll")==module&&visual::verifiedModuleFile(module,"4d01ed9fb856d57ce549b8587c386f361083ee581b001295fac0eff4c835d52d");
 if(verified){
  std::array<std::uint8_t,sizeof(branch::GateBytes)> gate{};
  std::array<std::uint8_t,sizeof(nativeprobe::CheckedGetter)> getter{};
  std::array<std::uint8_t,sizeof(nativeprobe::GateCallerPrefix)> caller{};
  std::uint32_t primary=0,secondary=0,col=0,slot=0;
  auto& r=source_entities::reader;
  next->nativeSignature=source_entities::wire::load(r,next->base,primary)&&primary==image+branch::PrimaryTableRva&&
   source_entities::wire::load(r,next->base+4,secondary)&&secondary==image+branch::RenderableTableRva&&
   source_entities::wire::load(r,secondary-4,col)&&col==image+branch::RenderableColRva&&
   source_entities::wire::load(r,secondary+branch::DrawSlot*4,slot)&&slot==image+branch::EntryRva&&
   r.read(image+branch::LocalGateRva,gate.data(),gate.size())&&branch::matches(gate.data(),gate.size(),true)&&
   r.read(image+GetterRva,getter.data(),getter.size())&&nativeprobe::decode(getter.data(),getter.size()).kind==nativeprobe::GetterKind::CheckedArgument&&
   r.read(image+branch::LocalGateRva-96,caller.data(),caller.size())&&nativeprobe::callerMatches(caller.data(),caller.size());
  dump(image,GetterRva,64,"checked-getter");
  dump(image,branch::LocalGateRva-96,96+sizeof(branch::GateBytes),"gate-context");
  dump(image,0x270010,192,"override-view-entry");
  std::uint32_t method=0;
  if(primary==image+branch::PrimaryTableRva&&source_entities::wire::load(r,primary+0x23c,method)&&method>=image&&method-image<source_camera::ClientImageSize)
   dump(image,method-image,192,"checked-getter-predicate");
 }
 std::string desc="FPB_ACTION_SCHEMA nativeSignature="+std::to_string(next->nativeSignature)+" epoch="+std::to_string(next->epoch)+" handle="+std::to_string(next->handle);
 for(unsigned i=0;i<fieldCount;++i)desc+=" "+std::string(names[i])+"="+std::to_string(next->offsets[i])+"/"+std::to_string(next->types[i]);
 source_camera::log(desc);
 std::atomic_store(&schema,std::shared_ptr<const Schema>(next));
}
inline std::uint32_t raw(const Schema& s,unsigned i,bool& ok){
 std::uint32_t value=0;ok=false;
 if(i>=fieldCount||s.offsets[i]<0||s.types[i]<0||s.types[i]>1)return 0;
 auto address=std::uint64_t(s.base)+unsigned(s.offsets[i]);if(address+4>0x100000000ull)return 0;
 ok=source_entities::wire::load(source_entities::reader,std::uint32_t(address),value);return value;
}
inline float asFloat(std::uint32_t value,bool ok){
 float f=0;std::memcpy(&f,&value,4);return ok&&std::isfinite(f)?f:std::numeric_limits<float>::quiet_NaN();
}
inline void sample(const Schema& s,const char* stage,const dango::GameCameraFrame* frame,int flags,int modified) noexcept {
 if(!identity(s))return;
 std::array<std::uint32_t,fieldCount> v{};std::array<bool,fieldCount> ok{};unsigned valid=0;
 for(unsigned i=0;i<fieldCount-1;++i){v[i]=raw(s,i,ok[i]);if(ok[i])valid|=1u<<i;}
 std::optional<dango::Vec3> origin;
 if(s.offsets[12]>=0&&s.types[12]==2&&std::uint64_t(s.base)+unsigned(s.offsets[12])+sizeof(dango::Vec3)<=0x100000000ull){
  dango::Vec3 o{};if(source_entities::wire::load(source_entities::reader,s.base+unsigned(s.offsets[12]),o)&&dynamic::valid(o))origin=o;
 }
 auto shoulder=viewcompat::readShoulder();
 viewcompat::Observation geo{};dango::CameraPose pose{};
 bool camera=frame&&frame->active&&dango::cameraPose(*frame,pose);
 if(camera)geo=viewcompat::classify(pose,origin,shoulder);
 int rawGate=-1,predicate=-1,originalWouldDraw=-1,jz=-1;
 if(s.nativeSignature&&GetModuleHandleW(L"client.dll")==source_camera::clientModule){
  auto& r=source_entities::reader;std::uint32_t primary=0,method=0,address=0;
  std::uint8_t b=0;
  if(source_entities::wire::load(r,s.base,primary)&&primary==s.image+branch::PrimaryTableRva&&
     nativeprobe::fieldAddress(s.base,address)&&source_entities::wire::load(r,address,b)){
   rawGate=int(b);
   if(source_entities::wire::load(r,primary+0x23c,method)&&method>=s.image&&method-s.image<source_camera::ClientImageSize){
    auto p=source_entities::wire::byteGetter(r,method,s.base);if(p)predicate=int(*p);
   }
   if(predicate==1)originalWouldDraw=int(rawGate!=0);
  }
  if(source_entities::wire::load(r,s.image+branch::DisplacementRva,b))jz=int(b);
 }
 // Network storage widths are not assumed; raw words are logged. A=1 only
 // for a complete small integer word, B is deliberately unverified.
 int action=ok[0]&&v[0]<=32?int(v[0]):-1;
 const int candidateA=action<0?-1:int(action==1);
 // This is only a clock-correlation hypothesis, not the native camera predicate.
 const float force=asFloat(v[3],ok[3]&&s.types[3]==1),sim=asFloat(v[6],ok[6]);
 const int candidateB=std::isfinite(force)&&std::isfinite(sim)&&sim>0.f&&sim<10000000.f&&force>=0.f&&force<10000000.f?int(force>sim):-1;
 const int candidateC=originalWouldDraw;
 auto cfg=std::atomic_load(&options);
 Row row{};
 std::snprintf(row.text,sizeof(row.text),
 "FPB_ACTION stage=%s frame=%llu tick=%llu epoch=%u handle=%u compat=%s plan=%d committed=%s native=%d jz=%d flags=0x%x modified=%d cam=%d shoulder=%d geo=%s xy=%.2f z=%.2f eye=%.2f/%.2f/%.2f valid=0x%x actionRaw=0x%x action=%d owner=0x%x target=0x%x forceView=%.5f progressStart=%.5f progressDurationRaw=0x%x simTime=%.5f tickBaseRaw=0x%x observerRaw=0x%x observerTarget=0x%x drawPlayerRaw=0x%x thirdRaw=0x%x gateRaw=%d checkedPredicate=%d originalWouldDraw=%d candA=%d candB=%d candBSource=force-vs-sim-unverified candC=%d",
 stage,static_cast<unsigned long long>(source_camera::renderBegins.load()),static_cast<unsigned long long>(GetTickCount64()),unsigned(s.epoch),unsigned(s.handle),compatibilityLabel(cfg->compatibilityMode),int(frameDrawPath.load()),viewcompat::label(viewcompat::mode.load()),int(native::active.load()),jz,unsigned(flags),modified,int(camera),shoulder?int(*shoulder):-1,viewcompat::label(geo.evidence),double(geo.horizontal),double(geo.eyeHeight),double(pose.eye.x),double(pose.eye.y),double(pose.eye.z),valid,unsigned(v[0]),action,unsigned(v[2]),unsigned(v[1]),double(asFloat(v[3],ok[3]&&s.types[3]==1)),double(asFloat(v[4],ok[4]&&s.types[4]==1)),unsigned(v[5]),double(asFloat(v[6],ok[6])),unsigned(v[7]),unsigned(v[8]),unsigned(v[9]),unsigned(v[10]),unsigned(v[11]),rawGate,predicate,originalWouldDraw,candidateA,candidateB,candidateC);
 enqueue(row);
}
inline void pre() noexcept {try{
 visual::lifetime::Guard guard;if(!guard)return;
 auto s=std::atomic_load(&schema);if(s)sample(*s,"pre-prev-matrix",std::atomic_load(&source_camera::snapshot).get(),0,-1);
 }catch(...){}}
inline void post(const dango::GameCameraFrame& f) noexcept {try{
 refresh(f);auto s=std::atomic_load(&schema);if(s&&f.active)sample(*s,"post",&f,0,-1);
 }catch(...){}}
inline void draw(const void* info,int flags,bool modified) noexcept {try{
 auto s=std::atomic_load(&schema);if(!s||!info)return;
 std::uint32_t renderable=0;if(!drawcontext::read(info,24,renderable)||renderable!=s->base+4)return;
 static thread_local std::uint64_t lastFrame=~std::uint64_t{0};static thread_local unsigned count=0;
 auto frame=source_camera::renderBegins.load();if(frame!=lastFrame){lastFrame=frame;count=0;}if(count++>=8)return;
 dango::GameCameraFrame live{};const bool camera=source_camera::sampleDuringDraw(live);
 sample(*s,"studio-submit",camera?&live:nullptr,flags,int(modified));
 }catch(...){}}
}
