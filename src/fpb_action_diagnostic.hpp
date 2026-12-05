#pragma once
// Passive, diagnostic-build-only observation. Native camera candidates never
// alter the rendering policy or execute unresolved game getters.
#include "first_person_body_effects.hpp"
#include "first_person_native_probe_policy.hpp"
#include "fpb_native_camera.hpp"
#include "fpb_shadow_view_policy.hpp"
#include <filesystem>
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
 bool nativeSignature=false,inputSignature=false,inputLayout=false,forceSignature=false,playerCameraSignature=false,renderStackSignature=false;
 std::uint32_t engineImage=0;
 std::array<int,fieldCount> offsets{},types{};
};
inline std::shared_ptr<const Schema> schema;
struct Row {char text[3072]{};};
inline std::array<Row,4096> queue;
inline std::mutex queueMutex;
inline unsigned used=0;
inline std::atomic<unsigned> dropped{0},truncated{0};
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
 auto cut=truncated.exchange(0);if(cut)source_camera::log("FPB_ACTION truncated="+std::to_string(cut));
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
// Static reverse engineering of the SHA-matched uploaded client.dll:
// terrorlocaldata is a zero-offset embedded table with a direct-pointer
// table proxy. The float receive proxy writes directly to its destination.
inline bool forceField(std::uint32_t root,std::uint32_t image) {
 auto& r=source_entities::reader;using source_entities::wire::load;
 source_entities::wire::Table t{};
 if(!load(r,root,t)||t.count<0||t.count>2048)return false;
 constexpr unsigned char direct[]={0x55,0x8b,0xec,0x8b,0x45,0x10,0x8b,0x4d,0x0c,0x89,0x01,0x5d,0xc3};
 constexpr unsigned char floatProxy[]={0x55,0x8b,0xec,0x8b,0x45,0x08,0xd9,0x40,0x04,0x8b,0x4d,0x10,0xd9,0x19,0x5d,0xc3};
 unsigned char actual[sizeof(floatProxy)]{};
 if(!r.read(image+0xe9590,actual,sizeof(direct))||std::memcmp(actual,direct,sizeof(direct))||
    !r.read(image+0xe94c0,actual,sizeof(floatProxy))||std::memcmp(actual,floatProxy,sizeof(floatProxy)))return false;
 for(int i=0;i<t.count;++i){
  source_entities::wire::Prop p{};
  if(!load(r,t.props+unsigned(i)*sizeof(p),p))return false;
  if(source_entities::wire::text(r,p.name)!="terrorlocaldata")continue;
  if(p.type!=6||p.offset!=0||p.tableProxy!=image+0xe9590||!p.table)return false;
  source_entities::wire::Table child{};
  if(!load(r,p.table,child)||child.count<0||child.count>128||
     source_entities::wire::text(r,child.name)!="DT_TerrorLocalPlayerExclusive")return false;
  for(int j=0;j<child.count;++j){
   source_entities::wire::Prop cp{};
   if(!load(r,child.props+unsigned(j)*sizeof(cp),cp))return false;
   if(source_entities::wire::text(r,cp.name)=="m_TimeForceExternalView")
    return cp.type==1&&cp.offset==0x25fc&&cp.proxy==image+0xe94c0;
  }
  return false;
 }
 return false;
}
inline bool clockCode(std::uint32_t image) {
 unsigned char actual[20]{};
 constexpr unsigned char suffix[]={0xf3,0x0f,0x10,0x86,0xfc,0x25,0x00,0x00,0x0f,0x2f,0x41,0x0c,0x76,0x4d};
 std::uint32_t operand=0;
 if(!source_entities::reader.read(image+0x26b784,actual,sizeof(actual)))return false;
 std::memcpy(&operand,actual+2,4);
 return actual[0]==0x8b&&actual[1]==0x0d&&operand==image+0x6c49a8&&!std::memcmp(actual+6,suffix,sizeof(suffix));
}
// C_TerrorPlayer::vtable+0x3ec is a distinct native camera predicate.
// It returns true when its smoothed external distance is nonzero OR the
// view entity handle resolves. Verify the code, relocated operands, and
// vtable binding, then reproduce the read-only predicate without a call.
// Both engine matrix getters forward to CRender; its stack depth selects
// the inline main matrices or the matrices of the innermost pushed view.
// This depth is a nested-view hint, not a render pass enum.
inline bool engineStackCode(std::uint32_t image) {
 auto& r=source_entities::reader;
 constexpr unsigned char view[]={0x83,0xb9,0xe8,0x00,0x00,0x00,0x01,0x7e,0x1a,0x8b,0x81,0xe8,0x00,0x00,0x00,0x8b,0x89,0xdc,0x00,0x00,0x00,0x69,0xc0,0x94,0x01,0x00,0x00,0x8d,0x84,0x08,0x3c,0xff,0xff,0xff,0xc3,0x8d,0x41,0x1c,0xc3};
 constexpr unsigned char clip[]={0x83,0xb9,0xe8,0x00,0x00,0x00,0x01,0x7e,0x17,0x8b,0x81,0xe8,0x00,0x00,0x00,0x8b,0x89,0xdc,0x00,0x00,0x00,0x69,0xc0,0x94,0x01,0x00,0x00,0x8d,0x44,0x08,0xbc,0xc3,0x8d,0x81,0x9c,0x00,0x00,0x00,0xc3};
 unsigned char bytes[39]{};
 if(!r.read(image+0xc3130,bytes,sizeof(view))||std::memcmp(bytes,view,sizeof(view))||
    !r.read(image+0xc3160,bytes,sizeof(clip))||std::memcmp(bytes,clip,sizeof(clip)))return false;
 for(unsigned i=0;i<2;++i){
  const unsigned char tail[]={0x8b,0x01,0x8b,0x50,static_cast<unsigned char>(i?0x30:0x34),0xff,0xe2};
  if(!r.read(image+(i?0x5d630:0x5d620),bytes,13))return false;
  std::uint32_t address=0;std::memcpy(&address,bytes+2,4);
  if(bytes[0]!=0x8b||bytes[1]!=0x0d||address!=image+0x427bc0||
     std::memcmp(bytes+6,tail,sizeof(tail)))return false;
 }
 return true;
}
inline int engineStackDepth(const Schema& s) noexcept {
 if(!s.renderStackSignature||!s.engineImage||
    GetModuleHandleW(L"engine.dll")!=source_camera::engineModule||
    std::uintptr_t(source_camera::engineModule)!=s.engineImage)return -1;
 auto& r=source_entities::reader;using source_entities::wire::load;
 auto image=s.engineImage;std::uint32_t object=0,vt=0,col=0,view=0,clip=0;
 std::int32_t depth=-1;
 if(!load(r,image+0x427bc0,object)||object!=image+0x601f00||
    !load(r,object,vt)||vt!=image+0x3725b4||
    !load(r,vt-4,col)||col!=image+0x4152a4||
    !load(r,vt+0x30,view)||view!=image+0xc3130||
    !load(r,vt+0x34,clip)||clip!=image+0xc3160||
    !load(r,object+0xe8,depth)||depth<0||depth>128)return -1;
 return int(depth);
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
 bool found=false;std::uint32_t rootTable=0;
 for(const auto& c:source_entities::classes)if(c.second.name=="CTerrorPlayer"&&c.second.id==id&&c.second.schema){
  found=true;
  source_entities::wire::ClientClass cls{};
  if(source_entities::wire::load(source_entities::reader,c.first,cls)&&cls.table){
   rootTable=cls.table;
   for(const auto& hint:source_entities::wire::combatSchemaHints(source_entities::reader,cls.table))
    source_camera::log("FPB_ACTION_SCHEMA_HINT "+hint);
  }
  for(unsigned i=0;i<fieldCount;++i){auto it=c.second.fields.find(names[i]);if(it!=c.second.fields.end()&&it->second.offset<=65524u){next->offsets[i]=int(it->second.offset);next->types[i]=it->second.type;}}
  break;
 }
 if(!found)return;
 auto engine=source_camera::engineModule;
 if(engine&&GetModuleHandleW(L"engine.dll")==engine&&visual::verifiedModuleFile(engine,"d451800729322f25bfc65d58a408edb4f4243a8ea8c26fabccbba4bc7ecc1db3")){
  next->engineImage=std::uint32_t(std::uintptr_t(engine));next->renderStackSignature=engineStackCode(next->engineImage);
 }
 auto module=source_camera::clientModule;
 bool verified=module&&GetModuleHandleW(L"client.dll")==module&&visual::verifiedModuleFile(module,"4d01ed9fb856d57ce549b8587c386f361083ee581b001295fac0eff4c835d52d");
 if(verified){
  next->inputLayout=true;
  next->inputSignature=nativecamera::inputCode(image);
  next->playerCameraSignature=nativecamera::playerCameraCode(image,next->base);
  dump(image,0x25cc70,78,"player-external-camera-predicate");
  dump(image,0x2567f0,36,"player-camera-input-dispatch");
  dump(image,0x2569c8,128,"player-camera-distance-smoothing");
  dump(image,0x256d0a,64,"player-camera-offset-application");
  dump(image,0x25b984,24,"ledge-netprop-registration");
  next->forceSignature=forceField(rootTable,image)&&clockCode(image);
  if(next->forceSignature){next->offsets[3]=0x25fc;next->types[3]=1;}
  if(next->inputSignature)dump(image,0x12e0c0,66,"input-thirdperson-query");
  dump(image,0x12de30,97,"input-to-thirdperson");
  dump(image,0x12dea0,19,"input-to-firstperson");
  dump(image,0x1314e0,45,"input-split-slot");
  dump(image,0xc3f29,48,"override-view-input-query");
  dump(image,0x26b784,20,"force-view-clock-compare");
  dump(image,0x251a75,22,"force-view-recv-registration");
  dump(image,0x25ac21,29,"force-view-table-registration");
  dump(image,0x27c710,81,"input-thirdperson-query-guard");
  dump(image,0x2693b0,16,"use-action-dword-getter");
  dump(image,0x26b4d0,192,"native-external-camera-condition-entry");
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
 desc+=" inputLayout="+std::to_string(next->inputLayout)+" inputSignature="+std::to_string(next->inputSignature)+" forceSignature="+std::to_string(next->forceSignature)+" playerCameraSignature="+std::to_string(next->playerCameraSignature)+" renderStackSignature="+std::to_string(next->renderStackSignature);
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
struct CameraCandidates {
 unsigned inputChecks=0;std::uint32_t inputObject=0,inputVtable=0,inputCol=0,inputQuery=0;
 const char* inputReason="profile";
 inputtrust::QueryState queryState=inputtrust::QueryState::Invalid;
 int inputRaw=-1;
 int inputResult=-1,input0=-1,input1=-1,forceActive=-1,playerExternal=-1,viewEntityLive=-1,ledge=-1,incap=-1;
 std::uint32_t viewEntity=0xffffffffu,tongueOwner=0xffffffffu,pummelAttacker=0xffffffffu,carryAttacker=0xffffffffu,pounceAttacker=0xffffffffu,jockeyAttacker=0xffffffffu;
 float distance=std::numeric_limits<float>::quiet_NaN();
 std::array<float,3> playerOffset,eyeOffset;
 float clock=std::numeric_limits<float>::quiet_NaN();
 std::array<float,6> offsets;
 CameraCandidates(){const auto nan=std::numeric_limits<float>::quiet_NaN();offsets.fill(nan);playerOffset.fill(nan);eyeOffset.fill(nan);}
};
inline CameraCandidates cameraCandidates(const Schema& s,float force) noexcept {
 CameraCandidates out;auto& r=source_entities::reader;using source_entities::wire::load;
 if(!s.image||GetModuleHandleW(L"client.dll")!=source_camera::clientModule||
    std::uint32_t(std::uintptr_t(source_camera::clientModule))!=s.image)return out;
 if(s.inputLayout){
  auto input=nativecamera::readInput({s.image,s.inputLayout,s.playerCameraSignature},false);
  out.input0=input.slot0;out.input1=input.slot1;out.offsets=input.offsets;
  out.inputChecks=input.checks;out.inputObject=input.object;out.inputVtable=input.vt;
  out.inputCol=input.col;out.inputQuery=input.query;out.inputReason=input.reason;out.inputResult=input.result;
  out.queryState=input.queryState;out.inputRaw=input.rawConsensus;
 }
 if(s.playerCameraSignature){
  std::uint32_t vt=0,query=0;
  const auto player=nativecamera::readPlayer({s.image,s.inputLayout,s.playerCameraSignature},s.base);
  out.distance=player.distance;out.viewEntity=player.viewEntity;out.viewEntityLive=player.viewEntityLive;out.playerExternal=player.external;
  if(load(r,s.base,vt)&&vt==s.image+branch::PrimaryTableRva&&
     load(r,vt+0x3ec,query)&&query==s.image+0x25cc70){
   auto word=[&](unsigned off,std::uint32_t& v){return load(r,s.base+off,v);};
   auto flt=[&](unsigned off,float& v){float n=0;if(load(r,s.base+off,n)&&std::isfinite(n)&&std::abs(n)<100000.f)v=n;};
   auto byte=[&](unsigned off,int& v){std::uint8_t n=0;if(load(r,s.base+off,n)&&n<=1)v=int(n);};
   for(unsigned i=0;i<3;++i){flt(0x2648+i*4,out.playerOffset[i]);flt(0xf4+i*4,out.eyeOffset[i]);}
   byte(0x25ec,out.ledge);byte(0x1ea9,out.incap);
   word(0x1f6c,out.tongueOwner);word(0x2720,out.pummelAttacker);
   word(0x2714,out.carryAttacker);word(0x272c,out.pounceAttacker);word(0x274c,out.jockeyAttacker);
  }
 }
 if(s.forceSignature){
  std::uint32_t globals=0;float clock=0;
  if(load(r,s.image+0x6c49a8,globals)&&globals&&std::uint64_t(globals)+16<=0x100000000ull&&
     load(r,globals+0xc,clock)&&std::isfinite(clock)&&std::abs(clock)<10000000.f){
   out.clock=clock;
   if(std::isfinite(force)&&std::abs(force)<10000000.f)out.forceActive=int(force>clock);
  }
 }
 return out;
}
// Module/address attribution is metadata only, on the post-render thread.
// No replacement code bytes, disassembly, jump traversal or unknown calls.
inline void reportQuery(const Schema& s,const CameraCandidates& c) noexcept {try{
 static std::uint32_t image=0,query=0;
 static auto previous=inputtrust::QueryState::Invalid;
 static bool seen=false;
 if(seen&&image==s.image&&query==c.inputQuery&&previous==c.queryState)return;
 std::string name="unknown";
 std::uint32_t moduleBase=0;
 MEMORY_BASIC_INFORMATION region{};
 if(c.inputQuery){
  auto address=reinterpret_cast<void*>(std::uintptr_t(c.inputQuery));
  VirtualQuery(address,&region,sizeof(region));
  HMODULE owner{};
  if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
       reinterpret_cast<LPCWSTR>(address),&owner)&&owner){
   moduleBase=std::uint32_t(std::uintptr_t(owner));
   wchar_t path[1024]{};
   auto size=GetModuleFileNameW(owner,path,1024);
   if(size&&size<1024)name=std::filesystem::path(path).filename().u8string();
  }
 }
 char line[768]{};
 std::snprintf(line,sizeof(line),
  "FPB_INPUT_QUERY epoch=%u frame=%llu state=%s target=0x%x owner=\"%s\" moduleBase=0x%x moduleRva=0x%x regionType=0x%x regionState=0x%x protect=0x%x",
  unsigned(s.epoch),static_cast<unsigned long long>(source_camera::renderBegins.load()),inputtrust::label(c.queryState),
  unsigned(c.inputQuery),name.c_str(),unsigned(moduleBase),unsigned(moduleBase&&c.inputQuery>=moduleBase?c.inputQuery-moduleBase:0),
  unsigned(region.Type),unsigned(region.State),unsigned(region.Protect));
 source_camera::log(line);
 image=s.image;query=c.inputQuery;previous=c.queryState;seen=true;
 }catch(...){}}
inline shadowview::Policy shadowPolicy;
inline std::uint32_t shadowEpoch=0,shadowHandle=0xffffffffu,shadowBase=0;
inline std::uint64_t shadowLastFrame=~std::uint64_t{0};
inline void resetShadow() noexcept {shadowPolicy.reset();shadowEpoch=0;shadowHandle=0xffffffffu;shadowBase=0;shadowLastFrame=~std::uint64_t{0};}
inline void sample(const Schema& s,const char* stage,const dango::GameCameraFrame* frame,int flags,int modified) noexcept {
 if(!identity(s))return;
 std::array<std::uint32_t,fieldCount> v{};std::array<bool,fieldCount> ok{};unsigned valid=0;
 for(unsigned i=0;i<fieldCount-1;++i){v[i]=raw(s,i,ok[i]);if(ok[i])valid|=1u<<i;}
 std::optional<dango::Vec3> origin;
 if(s.offsets[12]>=0&&s.types[12]==2&&std::uint64_t(s.base)+unsigned(s.offsets[12])+sizeof(dango::Vec3)<=0x100000000ull){
  dango::Vec3 o{};if(source_entities::wire::load(source_entities::reader,s.base+unsigned(s.offsets[12]),o)&&dynamic::valid(o))origin=o;
 }
 auto shoulder=viewcompat::readShoulder();
 viewcompat::Observation geo{},independent{};dango::CameraPose pose{};
 bool camera=frame&&frame->active&&dango::cameraPose(*frame,pose);
 if(camera){geo=viewcompat::classify(pose,origin,shoulder);independent=viewcompat::classify(pose,origin,std::nullopt);}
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
 const auto candidates=cameraCandidates(s,force);
 auto cfg=std::atomic_load(&options);
 // Advance shadow latches exactly once per real post frame. Pre and Studio
 // retain all live observations, but cannot advance or publish a shadow mode.
 // A is the actual Native commit only when that policy ran for this frame.
 const char* shadowA="not-sampled";
 const char* shadowB="not-sampled";
 const char* shadowC="not-sampled";
 const char* shadowD="not-sampled";
 const char* bReason="not-sampled";const char* cReason="not-sampled";const char* dReason="not-sampled";
 const char* bSlot0="not-sampled";const char* bSlot1="not-sampled";
 const char* cSlot0="not-sampled";const char* cSlot1="not-sampled";
 int shadowRaw=-1,shadowGuarded=-1;
 const auto frameNumber=source_camera::renderBegins.load();
 const bool postStage=std::strcmp(stage,"post")==0;
 if(postStage){
  reportQuery(s,candidates);
  if(cameraTransition.previous||!effectiveEnabled()||!frame||!frame->active){resetShadow();}
  else{
   if(shadowEpoch!=s.epoch||shadowHandle!=s.handle||shadowBase!=s.base){
    resetShadow();shadowEpoch=s.epoch;shadowHandle=s.handle;shadowBase=s.base;
   }
   if(shadowLastFrame!=frameNumber){
    shadowLastFrame=frameNumber;
    const auto r=shadowPolicy.update(action,shoulder?int(*shoulder):-1,candidates.inputRaw,
      candidates.playerExternal,independent,camera,camera&&origin.has_value(),frame->tick,s.epoch,candidates.input0,candidates.input1);
    shadowRaw=r.raw;shadowGuarded=r.guarded;
    bSlot0=viewcompat::label(r.bSlot[0]);bSlot1=viewcompat::label(r.bSlot[1]);
    cSlot0=viewcompat::label(r.cSlot[0]);cSlot1=viewcompat::label(r.cSlot[1]);
    shadowB=viewcompat::label(r.b);shadowC=viewcompat::label(r.c);shadowD=viewcompat::label(r.d);
    bReason=viewcompat::nativeLabel(r.bReason);cReason=viewcompat::nativeLabel(r.cReason);dReason=viewcompat::testLabel(r.dReason);
    if(cfg->compatibilityMode==CompatibilityMode::Native&&frameCompatibility.load()==CompatibilityMode::Native&&localTick.load()==frame->tick)
     shadowA=viewcompat::label(viewcompat::mode.load());
   }
  }
 }
 Row row{};
 const int written=std::snprintf(row.text,sizeof(row.text),
 "FPB_ACTION stage=%s frame=%llu tick=%llu epoch=%u handle=%u compat=%s plan=%d committed=%s native=%d jz=%d flags=0x%x modified=%d cam=%d shoulder=%d geo=%s xy=%.2f z=%.2f eye=%.2f/%.2f/%.2f valid=0x%x actionRaw=0x%x action=%d owner=0x%x target=0x%x forceView=%.5f progressStart=%.5f progressDurationRaw=0x%x simTime=%.5f tickBaseRaw=0x%x observerRaw=0x%x observerTarget=0x%x drawPlayerRaw=0x%x thirdRaw=0x%x gateRaw=%d checkedPredicate=%d originalWouldDraw=%d candA=%d candB=%d candBSource=force-vs-sim-unverified candC=%d geoIndependent=%s testReason=%s testAction=%d inputSlot0=%d inputSlot1=%d inputOffset0=%.3f/%.3f/%.3f inputOffset1=%.3f/%.3f/%.3f forceClock=%.5f forceVsClock=%d playerExternal=%d nativeDistance=%.5f nativeOffset=%.3f/%.3f/%.3f viewEntity=0x%x viewEntityLive=%d eyeOffset=%.3f/%.3f/%.3f ledge=%d incap=%d tongueOwner=0x%x pummelAttacker=0x%x carryAttacker=0x%x pounceAttacker=0x%x jockeyAttacker=0x%x renderViewDepth=%d inputRead=%d inputChecks=0x%x inputReason=%s inputObject=0x%x inputVtable=0x%x inputCol=0x%x inputQuery=0x%x decisionInput=%d decisionPlayer=%d decisionInputReason=%s nativeReason=%s guessActionBlocked=%d decisionChecks=0x%x decisionActiveSlot=%d inputRawConsensus=%d inputQueryState=%s decisionRaw=%d decisionQueryState=%s shadowA=%s shadowB=%s shadowC=%s shadowD=%s shadowBReason=%s shadowCReason=%s shadowDReason=%s shadowRaw=%d shadowGuarded=%d shadowBSlot0=%s shadowBSlot1=%s shadowCSlot0=%s shadowCSlot1=%s shoulderSwitchPending=%d shoulderSwitchEdges=%u",
 stage,static_cast<unsigned long long>(source_camera::renderBegins.load()),static_cast<unsigned long long>(GetTickCount64()),unsigned(s.epoch),unsigned(s.handle),compatibilityLabel(cfg->compatibilityMode),int(frameDrawPath.load()),viewcompat::label(viewcompat::mode.load()),int(native::active.load()),jz,unsigned(flags),modified,int(camera),shoulder?int(*shoulder):-1,viewcompat::label(geo.evidence),double(geo.horizontal),double(geo.eyeHeight),double(pose.eye.x),double(pose.eye.y),double(pose.eye.z),valid,unsigned(v[0]),action,unsigned(v[2]),unsigned(v[1]),double(asFloat(v[3],ok[3]&&s.types[3]==1)),double(asFloat(v[4],ok[4]&&s.types[4]==1)),unsigned(v[5]),double(asFloat(v[6],ok[6])),unsigned(v[7]),unsigned(v[8]),unsigned(v[9]),unsigned(v[10]),unsigned(v[11]),rawGate,predicate,originalWouldDraw,candidateA,candidateB,candidateC,viewcompat::label(independent.evidence),viewcompat::testLabel(viewcompat::testReason.load()),viewcompat::testAction.load(),candidates.input0,candidates.input1,double(candidates.offsets[0]),double(candidates.offsets[1]),double(candidates.offsets[2]),double(candidates.offsets[3]),double(candidates.offsets[4]),double(candidates.offsets[5]),double(candidates.clock),candidates.forceActive,candidates.playerExternal,double(candidates.distance),double(candidates.playerOffset[0]),double(candidates.playerOffset[1]),double(candidates.playerOffset[2]),unsigned(candidates.viewEntity),candidates.viewEntityLive,double(candidates.eyeOffset[0]),double(candidates.eyeOffset[1]),double(candidates.eyeOffset[2]),candidates.ledge,candidates.incap,unsigned(candidates.tongueOwner),unsigned(candidates.pummelAttacker),unsigned(candidates.carryAttacker),unsigned(candidates.pounceAttacker),unsigned(candidates.jockeyAttacker),engineStackDepth(s),candidates.inputResult,candidates.inputChecks,candidates.inputReason,unsigned(candidates.inputObject),unsigned(candidates.inputVtable),unsigned(candidates.inputCol),unsigned(candidates.inputQuery),nativecamera::decisionInput.load(),nativecamera::decisionPlayer.load(),nativecamera::decisionInputReason.load(),viewcompat::nativeLabel(viewcompat::nativeReason.load()),int(viewcompat::guessActionBlocked.load()),nativecamera::decisionChecks.load(),nativecamera::decisionActiveSlot.load(),candidates.inputRaw,inputtrust::label(candidates.queryState),nativecamera::decisionRaw.load(),inputtrust::label(nativecamera::decisionQueryState.load()),shadowA,shadowB,shadowC,shadowD,bReason,cReason,dReason,shadowRaw,shadowGuarded,bSlot0,bSlot1,cSlot0,cSlot1,int(viewcompat::shoulderSwitchPending.load()),viewcompat::shoulderSwitchEdges.load());
 if(written<0||std::size_t(written)>=sizeof(row.text)){++truncated;return;}
 enqueue(row);
}
inline void pre() noexcept {try{
 visual::lifetime::Guard guard;if(!guard)return;
 auto s=std::atomic_load(&schema);if(s)sample(*s,"pre-prev-matrix",std::atomic_load(&source_camera::snapshot).get(),0,-1);
 }catch(...){}}
inline void post(const dango::GameCameraFrame& f) noexcept {try{
 refresh(f);auto s=std::atomic_load(&schema);if(s&&f.active&&identity(*s))sample(*s,"post",&f,0,-1);else resetShadow();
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
