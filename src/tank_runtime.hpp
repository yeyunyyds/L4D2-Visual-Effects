#pragma once
#include "tank_cvars.hpp"
#include "tank_sequence.hpp"
#include "tank_sequence_catalog.hpp"
#include "tank_observed_timer.hpp"
#include "tank_layer_attack.hpp"
#include "tank_visual_state.hpp"
#include "menu_format.hpp"
#include "class_catalog.hpp"
#include "tank_local.hpp"
#include "studio_draw_context.hpp"
#include "first_person_body_patch.hpp"
#include "native_context.hpp"
#include <mutex>
namespace visual::tank {
inline std::atomic<bool> faulted{false};
struct PublishedResult : Result {
 std::map<std::uint32_t,ObservedTimer> timers;
 PublishedResult()=default;
 PublishedResult(Result result,std::map<std::uint32_t,ObservedTimer> readings)
  :Result(std::move(result)),timers(std::move(readings)){}
};
inline std::shared_ptr<const PublishedResult> emptyResult=std::make_shared<const PublishedResult>();
inline std::shared_ptr<const Settings> options=std::make_shared<const Settings>();
inline std::shared_ptr<const PublishedResult> snapshot=emptyResult;
inline std::mutex animationMutex;
inline std::map<std::uint32_t,RenderAnchor> renderAnchors;
inline std::map<std::uint32_t,std::pair<std::uint64_t,Vec3>> mainDrawAnchors;
inline std::map<std::uint32_t,nativecontext::AnchorQualification> anchorQualifications;
inline std::atomic<bool> nativeAnchorsReady{false};
inline std::uint32_t anchorEpoch=0;
// Render callbacks supply only entity-following positions. Animation semantics
// come directly from the known sequence catalog and sampled network overlays.
inline void observeAnchor(const Record& record,std::uint32_t epoch,const Vec3& origin){
 auto now=GetTickCount64();RenderAnchor pose{epoch,record.handle,now,origin};
 if(!record.networkOrigin||!validRenderAnchor(pose,epoch,record.handle,now,*record.networkOrigin))return;
 nativecontext::NativeView view{};const bool main=nativecontext::readView(view)&&view.id==0;
 std::lock_guard<std::mutex> lock(animationMutex);if(renderAnchors.size()>16)renderAnchors.clear();renderAnchors[record.handle]=pose;
 if(main){if(mainDrawAnchors.size()>16)mainDrawAnchors.clear();mainDrawAnchors[record.handle]={source_camera::renderBegins.load(),origin};}
}
struct ObserverIndex {
 std::shared_ptr<const Frame> frame;
 std::map<unsigned,const Record*> byIndex;
 std::map<std::uint32_t,const Record*> byBase,byRenderable;
 bool renderablesComplete=false;
};
inline auto emptyObserverIndex=std::make_shared<const ObserverIndex>();
inline std::shared_ptr<const ObserverIndex> observerIndex=emptyObserverIndex;
inline bool hasObserverTargets(){return !std::atomic_load(&observerIndex)->byIndex.empty();}
inline void refreshObserverIndex(const std::shared_ptr<const Frame>& frame){
 if(std::atomic_load(&observerIndex)->frame==frame)return;
 auto next=std::make_shared<ObserverIndex>();next->frame=frame;
 next->renderablesComplete=source_entities::list&&source_camera::clientModule;
 const auto object=std::uint32_t(reinterpret_cast<std::uintptr_t>(source_entities::list));
 const auto entries=std::uint32_t(std::int64_t(object)+source_entities::profile::EntryBaseDelta);
 const auto image=std::uint32_t(reinterpret_cast<std::uintptr_t>(source_camera::clientModule));
 using namespace visual::firstperson::branch;
 for(const auto& r:frame->records)if(tank(r)){
  next->byIndex.emplace(r.index,&r);
  source_entities::wire::Entry entry{};
  if(!source_entities::list||!source_entities::wire::load(source_entities::reader,entries+r.index*sizeof(entry),entry)||!entry.entity||entry.serial!=r.serial){next->renderablesComplete=false;continue;}
  next->byBase.emplace(entry.entity,&r);
  std::uint32_t primary=0,secondary=0,col=0;
  const auto candidate=entry.entity+4;
  // The profiled C_TerrorPlayer layout is also used by FPB. Verify the
  // actual object tables and getter before using it to reject other draws.
  if(!image||r.className!="CTerrorPlayer"||
     !source_entities::wire::load(source_entities::reader,entry.entity,primary)||primary!=image+PrimaryTableRva||
     !source_entities::wire::load(source_entities::reader,candidate,secondary)||secondary!=image+RenderableTableRva||
     !source_entities::wire::load(source_entities::reader,secondary-4,col)||col!=image+RenderableColRva||
     drawcontext::resolveBase(candidate)!=std::optional<std::uint32_t>{entry.entity}){
   next->renderablesComplete=false;continue;
  }
  next->byRenderable.emplace(candidate,&r);
 }
 std::atomic_store(&observerIndex,std::shared_ptr<const ObserverIndex>(std::move(next)));
}
inline void observeModel(std::uint32_t,int index,const Vec3& origin){
 // The verified index is the cheap rejection path for ordinary model draws.
 if(index<0)return;
 auto targets=std::atomic_load(&observerIndex);
 auto found=targets->byIndex.find(unsigned(index));if(found==targets->byIndex.end())return;
 if(faulted||!std::atomic_load(&options)->enabled)return;
 auto frame=std::atomic_load(&source_entities::combatSnapshot);if(targets->frame!=frame)return;
 auto camera=std::atomic_load(&source_camera::snapshot);auto now=GetTickCount64();
 if(!camera->active||camera->epoch!=frame->epoch||now<frame->tick||now-frame->tick>250)return;
 const auto& r=*found->second;{
  if(!source_entities::list)return;auto object=std::uint32_t(reinterpret_cast<std::uintptr_t>(source_entities::list));auto entries=std::uint32_t(std::int64_t(object)+source_entities::profile::EntryBaseDelta);source_entities::wire::Entry entry;
  if(source_entities::wire::load(source_entities::reader,entries+r.index*sizeof(entry),entry)&&entry.entity&&entry.serial==r.serial)observeAnchor(r,frame->epoch,origin);
 }
}
// The fast model path can bypass DrawModelExecute. Observe the existing Studio
// hook too, even while stretching is off. Resolve only Tank renderables via the
// already-validated tiny getter and full entity serial. Never issue GPU commands.
inline void observeStudio(std::uint32_t,std::uint32_t renderable,const Vec3& origin){
 if(!renderable)return;
 auto targets=std::atomic_load(&observerIndex);
 if(targets->byIndex.empty())return;
 auto hit=targets->byRenderable.find(renderable);
 const Record* record=hit==targets->byRenderable.end()?nullptr:hit->second;
 // A complete verified index rejects other models before camera, settings,
 // time and combat snapshot reads. Incomplete layouts retain the old fallback.
 if(!record&&targets->renderablesComplete)return;
 if(faulted||!std::atomic_load(&options)->enabled)return;
 auto frame=std::atomic_load(&source_entities::combatSnapshot);if(targets->frame!=frame)return;
 auto camera=std::atomic_load(&source_camera::snapshot);auto now=GetTickCount64();
 if(!camera->active||frame->epoch!=camera->epoch||now<frame->tick||now-frame->tick>250||!source_entities::list)return;
 auto base=drawcontext::resolveBase(renderable);
 if(!base)return;
 if(!record){
  auto match=targets->byBase.find(*base);
  if(match!=targets->byBase.end())record=match->second;
  else {
   // A target entry may have become readable since the index was published.
   for(const auto& pair:targets->byIndex){
    source_entities::wire::Entry e{};
    const auto object=std::uint32_t(reinterpret_cast<std::uintptr_t>(source_entities::list));
    const auto entries=std::uint32_t(std::int64_t(object)+source_entities::profile::EntryBaseDelta);
    const auto& r=*pair.second;
    if(source_entities::wire::load(source_entities::reader,entries+r.index*sizeof(e),e)&&e.entity==*base&&e.serial==r.serial){record=&r;break;}
   }
  }
 }
 if(!record)return;
 auto object=std::uint32_t(reinterpret_cast<std::uintptr_t>(source_entities::list));
 auto entries=std::uint32_t(std::int64_t(object)+source_entities::profile::EntryBaseDelta);
 source_entities::wire::Entry entry{};
 if(source_entities::wire::load(source_entities::reader,entries+record->index*sizeof(entry),entry)&&entry.entity==*base&&entry.serial==record->serial)observeAnchor(*record,frame->epoch,origin);

}
// Qualify each live handle separately. Compare only same-frame main-view
// observations; invisible Tanks need no fresh anchor. On any mismatch or
// missing validated origin, keep/reinstall Engine fallback.
inline void refreshNativeAnchors(const std::shared_ptr<const Frame>& frame,const dango::GameCameraFrame& camera){
 if(anchorEpoch!=camera.epoch){anchorEpoch=camera.epoch;anchorQualifications.clear();std::lock_guard<std::mutex> lock(animationMutex);mainDrawAnchors.clear();}
 const auto indexed=std::atomic_load(&observerIndex);const auto token=source_camera::renderBegins.load();
 bool allReady=!indexed->byIndex.empty()&&indexed->byBase.size()==indexed->byIndex.size();
 std::map<uint32_t,nativecontext::AnchorQualification> next;
 std::lock_guard<std::mutex> lock(animationMutex);
 for(const auto& pair:indexed->byBase){
  const auto& rec=*pair.second;auto q=anchorQualifications[rec.handle];
  const int rendered=nativecontext::tankRendered(pair.first,rec.index,rec.serial);
  if(rendered<0){allReady=false;next.emplace(rec.handle,q);continue;}
  if(rendered==1){
   Vec3 origin{};RenderAnchor value{frame->epoch,rec.handle,camera.tick,{}};
   const bool valid=nativecontext::tankAnchor(pair.first,origin);
   value.position=origin;
   if(!valid||!rec.networkOrigin||!validRenderAnchor(value,frame->epoch,rec.handle,camera.tick,*rec.networkOrigin)){
    allReady=false;next.emplace(rec.handle,q);continue;
   }
   auto draw=mainDrawAnchors.find(rec.handle);
   if(draw!=mainDrawAnchors.end()&&draw->second.first==token){
    ++nativecontext::anchorChecks;const bool same=dango::length(origin-draw->second.second)<=2.f;
    if(!same)++nativecontext::anchorMismatch;
    q.compare(token,same);
   }
   if(q.ready()){renderAnchors[rec.handle]=value;++nativecontext::anchorNative;}
  }
  allReady=allReady&&q.ready();next.emplace(rec.handle,q);
 }
 anchorQualifications=std::move(next);nativeAnchorsReady=allReady;
}
inline bool frameCleanupPending=false; // game callback only
inline void onFrame(const dango::GameCameraFrame& camera)try{
 static Predictor predictor;static std::shared_ptr<const Frame> previous;
 static std::uint32_t timerEpoch=0;static std::map<std::uint32_t,SwingStopwatch> timers;static std::map<std::uint32_t,LayerAttackDetector> layerDetectors;
 auto cfg=std::atomic_load(&options);auto frame=std::atomic_load(&source_entities::combatSnapshot);
 if(!cfg->enabled||!camera.active||faulted){nativeAnchorsReady=false;anchorQualifications.clear();frameCleanupPending=false;if(std::atomic_load(&observerIndex)!=emptyObserverIndex)std::atomic_store(&observerIndex,emptyObserverIndex);if(!previous&&std::atomic_load(&snapshot)==emptyResult)return;predictor.reset();previous.reset();timers.clear();layerDetectors.clear();{std::lock_guard<std::mutex> lock(animationMutex);renderAnchors.clear();mainDrawAnchors.clear();}if(std::atomic_load(&snapshot)!=emptyResult)std::atomic_store(&snapshot,emptyResult);return;}
 frameCleanupPending=true;
 if(frame->epoch!=camera.epoch||camera.tick<frame->tick||camera.tick-frame->tick>250){nativeAnchorsReady=false;std::atomic_store(&observerIndex,emptyObserverIndex);return;}
 refreshObserverIndex(frame);refreshNativeAnchors(frame,camera);if(previous==frame)return;previous=frame;
 auto out=predictor.update(*frame,*std::atomic_load(&parameters),*cfg,warningRequested(*cfg)?localPlayerHandle(*frame):0xffffffffu);
 if(timerEpoch!=out.epoch){timers.clear();layerDetectors.clear();timerEpoch=out.epoch;}
 std::map<std::uint32_t,SwingStopwatch> nextTimers;std::map<std::uint32_t,ObservedTimer> readings;
 std::map<std::uint32_t,LayerAttackDetector> nextDetectors;
 for(auto& o:out.tanks){auto names=o.sequence?knownTankSequence(*o.sequence):std::nullopt;
  if(names)o.action=classify(*names)+": "+names->label;
  auto timer=timers.find(o.handle);SwingStopwatch watch=timer==timers.end()?SwingStopwatch{}:timer->second;
  const Record* actor=nullptr;for(const auto& r:frame->records)if(r.handle==o.handle){actor=&r;break;}
  std::vector<LayerSample> layers;if(actor)for(const auto& l:actor->animationLayers){LayerSample sample{l.index,l.sequence,l.cycle,l.weight,{}};
   sample.names=knownTankSequence(l.sequence);layers.push_back(std::move(sample));
  }
  auto oldDetector=layerDetectors.find(o.handle);auto detector=oldDetector==layerDetectors.end()?LayerAttackDetector{}:oldDetector->second;
  auto layer=detector.update(out.clock.time,actor&&actor->animationLayerReason==dango::animation::SampledReason,layers);
  nextDetectors[o.handle]=std::move(detector);if(layer.active)o.action="attack-layer: "+layer.names.label;
  auto reading=watch.update(out.clock.time,out.tick,o.sequence.value_or(-1),o.cycle,names,out.parameters.interval,out.parameters.missInterval,false,layer.onset,out.parameters.windup);
   // The visible value is based on observed onset and live attack parameters.
  o.cooldown=reading.remaining;readings[o.handle]=reading;nextTimers[o.handle]=watch;
 }
 layerDetectors=std::move(nextDetectors);
 timers=std::move(nextTimers);
 std::atomic_store(&snapshot,std::make_shared<const PublishedResult>(std::move(out),std::move(readings)));
}
catch(...){nativeAnchorsReady=false;faulted=true;std::atomic_store(&snapshot,emptyResult);}
inline std::string menu(std::uintptr_t page=320){auto cfg=std::atomic_load(&options);auto f=std::atomic_load(&snapshot);auto p=std::atomic_load(&parameters);auto v=std::atomic_load(&visualSettings);const auto& observed=f->timers;
 auto number=[](std::optional<float> n){return n?std::to_string(int(*n*10)/10.f):std::string(u8"未知");};
 auto displayLabel=!cfg->enabled?u8"显示内容（待开启总开关）":!cfg->draw?u8"显示内容（画面关）":(!v->showBar&&!v->showRange&&!v->showDirection&&!v->showTarget)?u8"显示内容（全部关闭）":u8"显示内容（画面开）";
 if(page==320)return menuPage(u8"Tank 预测",
  menuItem(cfg->enabled?u8"总开关：开":u8"总开关：关（默认）",330)+menuItem(displayLabel,322)+menuItem(u8"样式与位置预览",321)+menuItem(u8"当前 Tank 状态",323)+menuItem(u8"参数设置",324)+menuItem(u8"恢复 Tank 显示",364)+menuItem(u8"保存设置",101)+menuRow(u8"当前检测 Tank："+std::to_string(f->tanks.size()))+menuRow(u8"计时为估算，不代表真实命中边界"));
 if(page==328)return menuPage(u8"Tank · 范围内提醒",
 menuItem(cfg->warnBar?u8"进度条红色与红底：开":u8"进度条红色与红底：关",334)+menuItem(cfg->warnRange?u8"攻击范围红线：开":u8"攻击范围红线：关",335)+menuItem(cfg->warnFill?u8"攻击范围红色填充：开":u8"攻击范围红色填充：关",336)+menuItem(u8"保存设置",101)+menuRow(u8"仅检测本机存活求生者，按当前攻击扇区估算")+menuRow(u8"不按冷却判断，也不使用前瞻虚线；不保证实际命中")+menuRow(u8"计时条与范围提醒需开启对应显示项"));
 if(page==322)return menuPage(u8"Tank · 显示内容",
  menuItem(cfg->draw?u8"画面显示：开":u8"画面显示：关",331)+menuItem(v->showBar?u8"攻击计时条：开":u8"攻击计时条：关",372)+menuItem(v->showDirection?u8"朝向箭头：开":u8"朝向箭头：关",370)+menuItem(cfg->occludeHud?u8"计时条/箭头/范围：建筑遮挡 开":u8"计时条/箭头/范围：建筑遮挡 关",338)+menuItem(v->showRange?u8"攻击范围：开":u8"攻击范围：关",371)+menuItem(v->showTarget?u8"目标连线：开":u8"目标连线：关",373)+menuItem(u8"攻击范围内提醒",328)+menuItem(u8"样式与位置预览",321)+menuItem(u8"恢复 Tank 显示",364)+menuItem(u8"保存设置",101)+menuRow(u8"遮挡包含范围线/填充/前瞻虚线；目标连线不变")+menuRow(u8"实际显示须开启总开关"));
 if(page==323){std::string rows=menuRow(u8"当前检测 Tank："+std::to_string(f->tanks.size()));for(const auto& o:f->tanks){auto label=o.action.rfind("attack-layer:",0)==0?u8"正在出拳":o.action.rfind("throw-animation",0)==0?u8"正在投石":o.action.rfind("movement-animation",0)==0?u8"移动":o.action=="unknown"?u8"动作尚未识别":u8"待机或其他动作";rows+=menuRow("Tank #"+std::to_string(o.handle&4095)+" / "+label);auto e=observed.find(o.handle);rows+=menuRow(u8"估算剩余："+number(e==observed.end()?std::optional<float>{}:e->second.remaining)+u8" 秒");if(o.target)rows+=menuRow(std::string(o.target->source=="network-enemy"?u8"敌对目标：":o.target->source=="network-look-at"?u8"注视目标（仅参考）：":u8"朝向推测：")+o.target->name);if(warningRequested(*cfg))rows+=menuRow(!o.warning.known?u8"范围提醒：玩家或攻击范围数据不可用":std::string(o.warning.inside?u8"范围提醒：范围内 / 距离 ":u8"范围提醒：范围外 / 距离 ")+number(o.warning.distance));if(o.nearVerticalAim)rows+=menuRow(u8"竖直瞄准：暂不显示地面范围");}return menuPage(u8"Tank · 当前状态",rows+menuItem(u8"保存设置",101));}
 return menuPage(u8"Tank · 参数设置",menuItem(u8"位置前瞻："+std::to_string(cfg->horizonMs)+u8" 毫秒（切换）",333)+menuRow(u8"前摇："+number(p->windup)+u8" / 普通间隔："+number(p->interval))+menuRow(u8"手长参数："+number(p->range))+menuRow(u8"按游戏参数估算，不代表实际命中或安全窗口")+menuItem(u8"保存设置",101));
}
inline bool action(std::uintptr_t id){if(id!=330&&id!=331&&id!=333&&id!=334&&id!=335&&id!=336&&id!=338)return false;auto s=*std::atomic_load(&options);if(id==330){source_entities::resetRequested=true;s.enabled=!s.enabled;if(s.enabled){faulted=false;display::resumeRequested=true;}}if(id==331){s.draw=!s.draw;if(s.draw)display::resumeRequested=true;}if(id==334)s.warnBar=!s.warnBar;if(id==335)s.warnRange=!s.warnRange;if(id==336)s.warnFill=!s.warnFill;if(id==338)s.occludeHud=!s.occludeHud;if(id==333)s.horizonMs=s.horizonMs>=500?0:s.horizonMs+100;std::atomic_store(&options,std::make_shared<const Settings>(s));return true;}
inline void poll(std::uint64_t now){pollCvars(now,!faulted&&std::atomic_load(&options)->enabled);}
}
