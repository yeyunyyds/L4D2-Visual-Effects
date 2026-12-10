#pragma once
#include "source_camera.hpp"
#include "source_entity_contract.hpp"
#include "source_entity_profile.hpp"
#include "source_entity_binding.hpp"
#include "entity_inventory.hpp"
#include "entity_identity_cache.hpp"
#include "native_target_policy.hpp"
#include "json.hpp"
#include "class_catalog.hpp"
#include <filesystem>
#include <fstream>
#include <map>
namespace source_entities {
using namespace dango;
namespace wire=dango::entitywire;
using Record=dango::inventory::Record;using Frame=dango::inventory::Frame;
inline std::atomic<bool> browseRequested{false},combatRequested{false};
inline std::shared_ptr<const Frame> combatSnapshot=std::make_shared<const Frame>();
inline uint64_t nextCombat=0;
inline unsigned localRequestedIndex=0; // game thread only
inline unsigned lastLocalIndex=0;
inline uint64_t nextLocal=0;
inline bool localRefreshRequested=false; // game callback only
inline void requestLocalRefresh() noexcept {localRefreshRequested=true;nextLocal=0;}
inline std::shared_ptr<const Frame> localSnapshot=std::make_shared<const Frame>();

inline std::shared_ptr<const dango::inventory::FollowRequest> followRequest=std::make_shared<dango::inventory::FollowRequest>();
inline std::shared_ptr<const Frame> followSnapshot=std::make_shared<Frame>();
inline uint64_t nextFollow=0;
inline std::shared_ptr<const Frame> snapshot=std::make_shared<Frame>();
inline std::atomic<bool> enabled{false},dumpRequested{false},resetRequested{false};
inline void* list=nullptr;inline void* modelInfo=nullptr;inline bool bound=false,faulted=false,wasEnabled=false;
inline bool modelReady=false;inline std::vector<std::string> bindingChecks;
inline uint32_t epoch=0;inline uint64_t nextCapture=0;inline std::atomic<uint64_t> fileFrames{0};
struct Reader {
 bool read(uint32_t address,void* out,size_t size)const{SIZE_T got=0;return address&&size<=256*1024&&uint64_t(address)+size<=0x100000000ull&&ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(uintptr_t(address)),out,size,&got)&&got==size;}
};
inline Reader reader;
struct ClassInfo {std::string name;int id=-1;wire::Fields fields;dango::animation::LayerLayout layers;bool schema=false;};
inline std::map<uint32_t,ClassInfo> classes;inline std::uint64_t classSchemaGeneration=0;inline std::map<int,std::string> models;
inline void publish(Frame frame){std::atomic_store(&snapshot,std::make_shared<const Frame>(std::move(frame)));}
inline void log(const std::string& text){source_camera::log("Entity inventory: "+text);}
template<size_t N> bool bytes(HMODULE module,uint32_t rva,const uint8_t(&wanted)[N]){uint8_t actual[N];return reader.read(uint32_t(reinterpret_cast<uintptr_t>(module))+rva,actual,N)&&!std::memcmp(actual,wanted,N);}
inline bool connect(){
 using namespace source_camera;bindingChecks.clear();modelReady=false;
 auto fail=[&](const std::string& why){bindingChecks.push_back(why);return false;};
 if(!hooked||!clientModule||!engineModule)return fail("Source camera/modules unavailable");
 if(!matchesImage(clientModule,ClientTimestamp,ClientImageSize,"entity client.dll")||!matchesImage(engineModule,EngineTimestamp,EngineImageSize,"entity engine.dll"))return fail("Client/engine image identity mismatch");
 using Factory=void*(__cdecl*)(const char*,int*);auto cf=reinterpret_cast<Factory>(GetProcAddress(clientModule,"CreateInterface"));auto ef=reinterpret_cast<Factory>(GetProcAddress(engineModule,"CreateInterface"));if(!cf)return fail("Client CreateInterface export unavailable");
 list=cf("VClientEntityList003",nullptr);modelInfo=ef?ef("VModelInfoClient004",nullptr):nullptr;
 auto client=uint32_t(reinterpret_cast<uintptr_t>(clientModule)),engine=uint32_t(reinterpret_cast<uintptr_t>(engineModule));
 auto raw=wire::inspectBinding(reader,"entity-list",uint32_t(reinterpret_cast<uintptr_t>(list)),client,profile::Object,profile::Vtable,profile::Methods);
 bindingChecks=raw.details;
 if(!raw.layout())return false;
 if(!bytes(clientModule,profile::Methods[6],profile::HighestCode))return fail("Entity highest-index code fingerprint mismatch");
 if(!bytes(clientModule,profile::Methods[2],profile::HandleCode))return fail("Entity handle-layout code fingerprint mismatch");
 bindingChecks.push_back(raw.details.empty()?"Entity raw layout verified; no entity-list virtual calls":"Uncalled entity-list virtual targets differ; using verified raw layout without virtual calls");
 auto model=wire::inspectBinding(reader,"model-info",uint32_t(reinterpret_cast<uintptr_t>(modelInfo)),engine,profile::ModelObject,profile::ModelVtable,profile::ModelMethods);
 bindingChecks.insert(bindingChecks.end(),model.details.begin(),model.details.end());
 constexpr uint32_t used=(1u<<1)|(1u<<3);
 bool modelCode=bytes(engineModule,profile::ModelMethods[1],profile::ModelCode),nameCode=bytes(engineModule,profile::ModelMethods[3],profile::NameCode);
 if(!modelCode)bindingChecks.push_back("Model GetModel code fingerprint mismatch");if(!nameCode)bindingChecks.push_back("Model GetModelName code fingerprint mismatch");
 modelReady=model.callable(used)&&modelCode&&nameCode&&executable(reinterpret_cast<void*>(uintptr_t(engine+profile::ModelMethods[1])))&&executable(reinterpret_cast<void*>(uintptr_t(engine+profile::ModelMethods[3])));
 bindingChecks.push_back(modelReady?"Model lookup methods verified":"Model lookup unavailable; raw entity inventory remains enabled (no model virtual calls)");
 return true;
}
inline bool modelBinding(){
 if(!modelReady)return false;auto module=source_camera::engineModule;auto base=uint32_t(reinterpret_cast<uintptr_t>(module));
 auto check=wire::inspectBinding(reader,"model-info",uint32_t(reinterpret_cast<uintptr_t>(modelInfo)),base,profile::ModelObject,profile::ModelVtable,profile::ModelMethods);
 return check.callable((1u<<1)|(1u<<3))&&bytes(module,profile::ModelMethods[1],profile::ModelCode)&&bytes(module,profile::ModelMethods[3],profile::NameCode);
}

inline bool method(uint32_t object,unsigned slot,uint32_t& function){uint32_t vt;return wire::load(reader,object,vt)&&source_camera::owns(reinterpret_cast<void*>(uintptr_t(vt)),source_camera::clientModule)&&wire::load(reader,vt+slot*4,function)&&source_camera::owns(reinterpret_cast<void*>(uintptr_t(function)),source_camera::clientModule)&&source_camera::executable(reinterpret_cast<void*>(uintptr_t(function)));}
inline std::optional<uint32_t> classAddress(uint32_t networkable){uint32_t fn;if(!method(networkable,profile::ClassSlot,fn))return {};return wire::addressGetter(reader,fn,networkable);}
inline std::array<dango::inventory::ClassIdentity,profile::MaxNetworked> identityCache{};
inline std::atomic<uint64_t> classCacheHits{0},classCacheMisses{0};
inline std::atomic<uint64_t> targetSkipped{0},targetRead{0},targetClassified{0};
inline std::map<uint32_t,bool> targetTypes;
inline uint64_t targetGeneration=~uint64_t{0};
inline bool targetCandidate(uint32_t cls){
 if(targetGeneration!=classSchemaGeneration){targetTypes.clear();targetGeneration=classSchemaGeneration;}
 const auto hit=targetTypes.find(cls);if(hit!=targetTypes.end())return hit->second;
 wire::ClientClass desc{};
 // An unreadable descriptor is not cached as a negative; use the legacy
 // readRecord path so a transient failure does not exclude a target.
 if(!source_camera::owns(reinterpret_cast<void*>(uintptr_t(cls)),source_camera::clientModule)||!wire::load(reader,cls,desc))return true;
 const auto name=wire::text(reader,desc.name);
 if(!wire::className(name))return true;
 ++targetClassified;const bool wanted=visual::nativecontext::targetClass(name);
 targetTypes.emplace(cls,wanted);return wanted;
}
inline std::optional<uint32_t> cachedClass(unsigned i,const wire::Entry& entry,uint32_t net,uint64_t now){
 if(i>=identityCache.size())return classAddress(net);
 auto& cached=identityCache[i];
 if(cached.matches(entry.entity,entry.serial,net,classSchemaGeneration,now)){++classCacheHits;return cached.cls;}
 ++classCacheMisses;auto cls=classAddress(net);cached={entry.entity,entry.serial,net,cls.value_or(0),classSchemaGeneration,now};return cls;
}
inline ClassInfo readClass(uint32_t address){
 ClassInfo out;wire::ClientClass c;if(!source_camera::owns(reinterpret_cast<void*>(uintptr_t(address)),source_camera::clientModule)||!wire::load(reader,address,c))return out;
 out.name=wire::text(reader,c.name);if(!wire::className(out.name)||c.id<0||c.id>4096){out.name.clear();return out;}out.id=c.id;out.schema=wire::fields(reader,c.table,out.fields,combatRequested.load());if(combatRequested){out.layers=dango::animation::animationLayerLayout(reader,c.table);}return out;
}
template<class T> std::optional<T> field(uint32_t base,const ClassInfo& c,const char* name,int type){auto it=c.fields.find(name);if(!c.schema||it==c.fields.end()||it->second.type!=type||uint64_t(base)+it->second.offset+sizeof(T)>0x100000000ull)return {};T value;if(!wire::load(reader,base+it->second.offset,value))return {};return value;}
inline std::optional<Vec3> vectorField(uint32_t base,const ClassInfo& c,const char* name){auto v=field<Vec3>(base,c,name,2);if(!v||!std::isfinite(v->x)||!std::isfinite(v->y)||!std::isfinite(v->z)||std::max({std::abs(v->x),std::abs(v->y),std::abs(v->z)})>1000000)return {};return v;}
inline std::string modelName(int index){
 if(!modelReady||index<=0||index>=4096)return {};auto known=models.find(index);if(known!=models.end())return known->second;
 // Only these two profiled engine read-only virtuals are dispatched. Entity
 // virtuals are decoded as tiny getters; unknown forms are not called.
 using GetModel=void*(__thiscall*)(void*,int);using Name=const char*(__thiscall*)(void*,const void*);
 if(!modelBinding()){modelReady=false;bindingChecks.push_back("Model profile changed; model lookup disabled without stopping raw entity inventory");log(bindingChecks.back());return {};}
 auto vt=*reinterpret_cast<void***>(modelInfo);auto model=reinterpret_cast<GetModel>(vt[1])(modelInfo,index);std::string name;
 if(model&&source_camera::readable(model,4)){auto ptr=reinterpret_cast<Name>(vt[3])(modelInfo,model);name=wire::text(reader,uint32_t(reinterpret_cast<uintptr_t>(ptr)),260);}
 if(!name.empty())models[index]=name;return name;
}
inline void getterHint(Frame& frame,const char* kind,uint32_t fn){
 if(!fn||frame.getterHints.size()>=16||!source_camera::owns(reinterpret_cast<void*>(uintptr_t(fn)),source_camera::clientModule))return;uint8_t code[12];if(!reader.read(fn,code,sizeof(code)))return;char prefix[96];std::snprintf(prefix,sizeof(prefix),"%s client+0x%x bytes=",kind,fn-uint32_t(reinterpret_cast<uintptr_t>(source_camera::clientModule)));std::string hint=prefix;const char* digits="0123456789abcdef";for(auto c:code){hint+=digits[c>>4];hint+=digits[c&15];}if(std::find(frame.getterHints.begin(),frame.getterHints.end(),hint)==frame.getterHints.end())frame.getterHints.push_back(std::move(hint));
}
// Class ID catalog follows only module-owned ClientClass descriptors. It does
// not dispatch GetAllClasses or any new game virtual method. Bounded per map.
inline visual::ClassCatalog classCatalog;
inline void catalogClasses(uint32_t address){
 classCatalog.observe(reader,address,[](uint32_t p){return source_camera::owns(reinterpret_cast<void*>(uintptr_t(p)),source_camera::clientModule);});

}
inline std::optional<Record> readRecord(unsigned i,const wire::Entry& entry,uint32_t net,Frame& frame,bool refreshLocalSchema=false){
 if(refreshLocalSchema&&i<identityCache.size())identityCache[i]={};
 ++frame.occupied;auto h=wire::handle(i,entry.serial);if(!h)return {};Record r;r.index=i;r.serial=entry.serial;r.handle=*h;
 auto cls=cachedClass(i,entry,net,frame.tick);if(!cls){++frame.unknownClass;uint32_t getter=0;if(method(net,profile::ClassSlot,getter))getterHint(frame,"class",getter);return {};}auto it=classes.find(*cls);if(it==classes.end())it=classes.emplace(*cls,readClass(*cls)).first;if(refreshLocalSchema){auto fresh=readClass(*cls);if(fresh.schema&&!fresh.name.empty()&&fresh.fields.count("m_iTeamNum")&&fresh.fields.count("m_iHealth")&&fresh.fields.count("m_lifeState")&&fresh.fields.count("m_nModelIndex")){bool changed=!it->second.schema||fresh.name!=it->second.name||fresh.id!=it->second.id;for(const auto* key:{"m_iTeamNum","m_iHealth","m_lifeState","m_nModelIndex"}){auto a=it->second.fields.find(key),b=fresh.fields.find(key);if((a==it->second.fields.end())!=(b==fresh.fields.end())||(a!=it->second.fields.end()&&b!=fresh.fields.end()&&(a->second.offset!=b->second.offset||a->second.type!=b->second.type)))changed=true;}if(changed){it->second=std::move(fresh);++classSchemaGeneration;}}}const auto& info=it->second;if(info.name.empty()){++frame.unknownClass;return {};}r.className=info.name;r.classId=info.id;catalogClasses(*cls);


 uint32_t fn;if(method(net,profile::DormantSlot,fn))r.dormant=wire::byteGetter(reader,fn,net);
 // The cached IsDormant bit is only a diagnostic comparison, not authority.
 uint32_t base=0,dataGetter=0;if(method(net,profile::DataBaseSlot,dataGetter)){auto b=wire::addressGetter(reader,dataGetter,net);if(b&&*b==entry.entity)base=*b;}
 if(!base){++frame.unknownBase;getterHint(frame,"data_base",dataGetter);}else if(!info.schema)++frame.unknownTables;else{
 r.networkOrigin=vectorField(base,info,"m_vecOrigin");r.networkAngles=vectorField(base,info,"m_angRotation");r.team=field<int>(base,info,"m_iTeamNum",0);r.character=field<int>(base,info,"m_survivorCharacter",0);r.zombieClass=field<int>(base,info,"m_zombieClass",0);r.effects=field<int>(base,info,"m_fEffects",0);r.health=field<int>(base,info,"m_iHealth",0);r.lifeState=field<uint8_t>(base,info,"m_lifeState",0);
 auto index=field<int16_t>(base,info,"m_nModelIndex",0);if(index){r.modelIndex=int(*index);r.modelName=modelName(*index);}
  r.collisionMins=vectorField(base,info,"m_Collision.m_vecMins");r.collisionMaxs=vectorField(base,info,"m_Collision.m_vecMaxs");
 if(combatRequested){
  r.eyeAngles=vectorField(base,info,"m_angEyeAngles");if(!r.eyeAngles){auto pitch=field<float>(base,info,"m_angEyeAngles[0]",1),yaw=field<float>(base,info,"m_angEyeAngles[1]",1);if(pitch&&yaw&&std::isfinite(*pitch)&&std::isfinite(*yaw)&&std::abs(*pitch)<=360&&std::abs(*yaw)<=36000)r.eyeAngles=Vec3{*pitch,*yaw,0};}
  r.velocity=vectorField(base,info,"m_vecVelocity[0]");if(!r.velocity)r.velocity=vectorField(base,info,"m_vecVelocity");
  r.lookAtHandle=field<uint32_t>(base,info,"m_lookatPlayer",0);r.enemyHandle=field<uint32_t>(base,info,"m_hEnemy",0);if(!r.enemyHandle)r.enemyHandle=field<uint32_t>(base,info,"m_hAttackTarget",0);
  if(r.className=="Tank"||(r.zombieClass&&*r.zombieClass==8))r.animationLayers=dango::animation::animationLayers(reader,base,info.layers,r.animationLayerReason);
  r.sequence=field<int>(base,info,"m_nSequence",0);r.animationCycle=field<float>(base,info,"m_flCycle",1);if(r.animationCycle&&(!std::isfinite(*r.animationCycle)||*r.animationCycle<0||*r.animationCycle>1))r.animationCycle.reset();r.simulationTime=field<float>(base,info,"m_flSimulationTime",1);
  // RecvProxy_SimulationTime receives an integer but stores a decoded FLOAT.
  if(!r.simulationTime)r.simulationTime=field<float>(base,info,"m_flSimulationTime",0);
  if(r.simulationTime&&(!std::isfinite(*r.simulationTime)||*r.simulationTime<0||*r.simulationTime>=10000000))r.simulationTime.reset();
  r.nextPrimaryAttack=field<float>(base,info,"m_flNextPrimaryAttack",1);r.nextAttack=field<float>(base,info,"m_flNextAttack",1);
 }
 // Rock sampling stays independent from the Tank combat sampler.
 if(r.className=="CTankRock"||r.className=="TankRock"||r.className=="CBaseCSGrenadeProjectile"){
  r.velocity=vectorField(base,info,"m_vecVelocity[0]");if(!r.velocity)r.velocity=vectorField(base,info,"m_vecVelocity");
  r.simulationTime.reset();r.thrower=field<uint32_t>(base,info,"m_hThrower",0);
 }
 r.parent=field<uint32_t>(base,info,"moveparent",0);r.parentAttachment=field<uint8_t>(base,info,"m_iParentAttachment",0);r.owner=field<uint32_t>(base,info,"m_hOwnerEntity",0);r.weaponOwner=field<uint32_t>(base,info,"m_hOwner",0);r.activeWeapon=field<uint32_t>(base,info,"m_hActiveWeapon",0);r.viewModel=field<uint32_t>(base,info,"m_hViewModel[0]",0);r.weaponParent=field<uint32_t>(base,info,"m_hCombatWeaponParent",0);if(!r.weaponParent&&(r.className.find("ViewModel")!=std::string::npos||r.className.find("Viewmodel")!=std::string::npos))r.weaponParent=field<uint32_t>(base,info,"m_hWeapon",0);
 }return r;
}
inline bool prepare(const GameCameraFrame& camera,Frame& frame){
 frame.epoch=camera.epoch;frame.tick=camera.tick;frame.bindingChecks=bindingChecks;frame.modelLookup=modelReady;
 if(!camera.active){frame.status="Waiting for active Source camera";return false;}
 if(faulted){frame.status="Entity ABI/profile mismatch; toggle diagnostics to retry";return false;}
 if(!bound){bound=connect();frame.bindingChecks=bindingChecks;frame.modelLookup=modelReady;log("Diagnostic build 6 binding checks");for(auto& detail:bindingChecks)log(detail);if(!bound){faulted=true;frame.status="Entity ABI/profile mismatch; see binding_checks";log(frame.status);return false;}log("Bound verified raw entity list; model lookup="+std::string(modelReady?"available":"unavailable"));}
 return true;
}
inline void capture(const GameCameraFrame& camera){
 Frame frame;if(!prepare(camera,frame)){publish(std::move(frame));return;}
 uint32_t object=uint32_t(reinterpret_cast<uintptr_t>(list));int highest=-1;
 if(!wire::load(reader,object+profile::HighestOffset,highest)||highest< -1||highest>=4096){faulted=true;frame.status="Entity highest-index validation failed";publish(std::move(frame));return;}
 std::array<wire::Entry,profile::MaxNetworked> entries{};struct Cache {uint32_t networkable;uint16_t dormant,padding;};std::array<Cache,profile::MaxNetworked> cache{};
 uint32_t entryBase=uint32_t(int64_t(object)+profile::EntryBaseDelta);
 if(!reader.read(entryBase,entries.data(),sizeof(entries))||!reader.read(object+profile::CacheOffset,cache.data(),sizeof(cache))){faulted=true;frame.status="Entity list memory unavailable";publish(std::move(frame));return;}
 const bool full=enabled.load(std::memory_order_acquire);
 for(unsigned i=0;i<unsigned(std::min(highest+1,int(profile::MaxNetworked)));++i){
  auto entry=entries[i];auto net=cache[i].networkable;
  if(!entry.entity||!net){identityCache[i]={};continue;}
  // Preserve full diagnostic inventory on explicit demand; ordinary Visual
  // consumers need only player/Tank/projectile records. Bulk identity scan
  // catches create/delete/serial changes without a native listener.
  if(!full){
   auto cls=cachedClass(i,entry,net,frame.tick);
   if(cls&&!targetCandidate(*cls)){++targetSkipped;++frame.occupied;continue;}
   ++targetRead;
  }
  auto record=readRecord(i,entry,net,frame);if(record)frame.records.push_back(std::move(*record));
 }
 frame.classCatalog=classCatalog.names;frame.bindingChecks=bindingChecks;frame.modelLookup=modelReady;frame.status=std::string(full?"Network inventory: ":"Target inventory: ")+std::to_string(frame.records.size())+" objects; position source=network properties; not render poses";publish(std::move(frame));
}
inline void captureLocal(const GameCameraFrame& camera,unsigned index,bool refreshSchema=false){
 Frame f;f.epoch=camera.epoch;f.tick=camera.tick;
 if(index&&index<profile::MaxNetworked&&prepare(camera,f)){
  auto object=uint32_t(reinterpret_cast<uintptr_t>(list));auto entries=uint32_t(int64_t(object)+profile::EntryBaseDelta);
  wire::Entry e{};uint32_t net=0;
  if(wire::load(reader,entries+index*sizeof(e),e)&&e.entity&&wire::load(reader,object+profile::CacheOffset+index*8,net)&&net){auto r=readRecord(index,e,net,f,refreshSchema);if(r)f.records.push_back(std::move(*r));}
 }
 std::atomic_store(&localSnapshot,std::make_shared<const Frame>(std::move(f)));
}
inline void captureFollow(const GameCameraFrame& camera,const dango::inventory::FollowRequest& request){
 Frame f;f.epoch=camera.epoch;f.tick=camera.tick;
 auto finish=[&](){f.bindingChecks=bindingChecks;f.modelLookup=modelReady;std::atomic_store(&followSnapshot,std::make_shared<const Frame>(std::move(f)));};
 if(request.epoch!=camera.epoch||!prepare(camera,f)){finish();return;}
 auto object=uint32_t(reinterpret_cast<uintptr_t>(list));std::set<uint32_t> seen;uint32_t handle=request.handle;
 for(unsigned depth=0;depth<16&&handle!=0xffffffffu;++depth){if(!seen.insert(handle).second)break;unsigned index=handle&4095;if(index>=profile::MaxNetworked)break;
 wire::Entry entry;uint32_t net=0;auto entries=uint32_t(int64_t(object)+profile::EntryBaseDelta);
 if(!wire::load(reader,entries+index*sizeof(wire::Entry),entry)||entry.serial!=(handle>>12)||!entry.entity||!wire::load(reader,object+profile::CacheOffset+index*8,net)||!net)break;
 auto record=readRecord(index,entry,net,f);if(!record)break;auto parent=record->parent;f.records.push_back(std::move(*record));if(!parent)break;handle=*parent;
 }f.status=f.records.empty()?"Follow target unavailable":"Target-only network pose update";finish();
}
// Bounded 20Hz refresh of already-discovered combat actors and their held weapon.
// Uses verified raw handles/getters only; no new game virtual dispatch.
inline void captureCombat(const GameCameraFrame& camera){
 Frame f;f.epoch=camera.epoch;f.tick=camera.tick;auto full=std::atomic_load(&snapshot);
 if(!camera.active||full->epoch!=camera.epoch||!bound||faulted){std::atomic_store(&combatSnapshot,std::make_shared<const Frame>(std::move(f)));return;}
 auto object=uint32_t(reinterpret_cast<uintptr_t>(list));auto entries=uint32_t(int64_t(object)+profile::EntryBaseDelta);std::set<uint32_t> wanted;
 for(const auto& r:full->records){bool player=r.className=="CTerrorPlayer"||r.className=="SurvivorBot"||r.className=="NextBotCombatCharacter"||r.className=="CCSPlayer"||r.className=="CBasePlayer";
  if(r.className=="Tank"||(player&&r.team&&(*r.team==2||(*r.team==3&&r.zombieClass&&*r.zombieClass==8)))){wanted.insert(r.handle);if(r.activeWeapon)wanted.insert(*r.activeWeapon);}
 }
 for(auto h:wanted){if(f.records.size()>=32)break;unsigned i=h&4095;if(i>=profile::MaxNetworked)continue;wire::Entry e;uint32_t net=0;
  if(!wire::load(reader,entries+i*sizeof(e),e)||e.serial!=(h>>12)||!e.entity||!wire::load(reader,object+profile::CacheOffset+i*8,net)||!net)continue;
  auto r=readRecord(i,e,net,f);if(r)f.records.push_back(std::move(*r));
 }std::atomic_store(&combatSnapshot,std::make_shared<const Frame>(std::move(f)));
}
inline void onFrame(const GameCameraFrame& camera)noexcept{
 try{auto request=std::atomic_load(&followRequest);bool active=enabled.load()||browseRequested.load()||request->enabled||localRequestedIndex!=0;if(!active){if(wasEnabled){classes.clear();++classSchemaGeneration;models.clear();classCatalog.clear();bound=faulted=modelReady=false;bindingChecks.clear();list=modelInfo=nullptr;std::atomic_store(&followSnapshot,std::make_shared<const Frame>());Frame f;f.epoch=camera.epoch;f.tick=camera.tick;publish(std::move(f));}if(lastLocalIndex)std::atomic_store(&localSnapshot,std::make_shared<const Frame>());wasEnabled=false;lastLocalIndex=0;nextLocal=0;return;}
 if(resetRequested.exchange(false)||!wasEnabled||epoch!=camera.epoch){classes.clear();++classSchemaGeneration;models.clear();classCatalog.clear();bound=faulted=modelReady=false;bindingChecks.clear();nextCapture=nextFollow=nextCombat=nextLocal=0;lastLocalIndex=0;epoch=camera.epoch;wasEnabled=true;}
 if(request->enabled&&camera.tick>=nextFollow){nextFollow=camera.tick+33;captureFollow(camera,*request);}
 if((enabled.load()||browseRequested.load())&&camera.tick>=nextCapture){nextCapture=camera.tick+200;capture(camera);}
 if(localRequestedIndex&&(localRefreshRequested||localRequestedIndex!=lastLocalIndex||camera.tick>=nextLocal)){const bool refresh=localRefreshRequested;localRefreshRequested=false;lastLocalIndex=localRequestedIndex;nextLocal=camera.tick+200;auto full=std::atomic_load(&snapshot);if(!refresh&&full->epoch==camera.epoch&&full->tick==camera.tick)std::atomic_store(&localSnapshot,full);else captureLocal(camera,localRequestedIndex,refresh);}
 else if(!localRequestedIndex&&lastLocalIndex){localRefreshRequested=false;lastLocalIndex=0;nextLocal=0;std::atomic_store(&localSnapshot,std::make_shared<const Frame>());}
 if(combatRequested&&camera.tick>=nextCombat){nextCombat=camera.tick+50;captureCombat(camera);}
 }catch(...){faulted=true;log("Capture stopped after an exception; toggle diagnostics to retry");}
}
inline nlohmann::json jsonFrame(const Frame& f){
 nlohmann::json out={{"schema",1},{"diagnostic_build",6},{"epoch",f.epoch},{"tick",f.tick},{"status",f.status},{"pose_space","network_raw"},{"occupied",f.occupied},{"unknown_class",f.unknownClass},{"unknown_base",f.unknownBase},{"unknown_tables",f.unknownTables},{"getter_hints",f.getterHints},{"binding_checks",f.bindingChecks},{"model_lookup_available",f.modelLookup},{"objects",nlohmann::json::array()}};
 for(auto& r:f.records){nlohmann::json item={{"handle",r.handle},{"index",r.index},{"serial",r.serial},{"class",r.className},{"class_id",r.classId},{"model",r.modelName}};
 auto vector=[&](const char* key,const std::optional<Vec3>& v){if(v)item[key]={v->x,v->y,v->z};};vector("origin",r.networkOrigin);vector("angles",r.networkAngles);
 if(r.parent)item["parent_handle"]=*r.parent;if(r.parentAttachment)item["parent_attachment"]=*r.parentAttachment;if(r.dormant)item["dormant_candidate"]=*r.dormant;if(r.team)item["team"]=*r.team;if(r.modelIndex)item["model_index"]=*r.modelIndex;if(r.owner)item["owner_handle"]=*r.owner;if(r.weaponOwner)item["weapon_owner_handle"]=*r.weaponOwner;if(r.activeWeapon)item["active_weapon_handle"]=*r.activeWeapon;if(r.viewModel)item["viewmodel_handle"]=*r.viewModel;out["objects"].push_back(std::move(item));}return out;
}
// Only called from the existing background worker; never writes on game/render threads.
inline void drain(const std::filesystem::path& directory){
 static uint64_t next=0,last=0;uint64_t tick=GetTickCount64();bool requested=dumpRequested.exchange(false);if(!requested&&(!enabled||tick<next))return;next=tick+1000;auto frame=std::atomic_load(&snapshot);if(!frame->tick||(!requested&&frame->tick==last))return;
 try{std::filesystem::create_directories(directory);auto output=jsonFrame(*frame);auto request=std::atomic_load(&followRequest);if(request->enabled){auto target=std::atomic_load(&followSnapshot);output["follow"]={{"request_epoch",request->epoch},{"request_handle",request->handle},{"snapshot",jsonFrame(*target)}};}std::ofstream file(directory/L"entities.jsonl",std::ios::app|std::ios::binary);file<<output.dump(-1,' ',false,nlohmann::json::error_handler_t::replace)<<'\n';file.flush();if(!file)throw std::runtime_error("write failed");last=frame->tick;++fileFrames;}
 catch(const std::exception& e){enabled=false;log(std::string("Diagnostic output failed: ")+e.what());}
}
}
