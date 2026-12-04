#pragma once
// Optional diagnostic build. No QPC, atomics or logging in ordinary builds.
#ifdef VISUAL_PERF_DIAGNOSTICS
#include <windows.h>
#include <atomic>
#include <array>
#include <cstdint>
#include <sstream>
#include <string>
#endif
namespace visual::perf {
enum class Metric { EntityCapture, ModuleFrame, ModuleTick, EngineObserve, StudioObserve, FPB, DrawField, DrawBase, DrawDispatch, RigMiss, Count };
#ifdef VISUAL_PERF_DIAGNOSTICS
inline constexpr unsigned count=unsigned(Metric::Count),bins=24;
struct Stats {
 std::atomic<std::uint64_t> calls{0},ticks{0},maximum{0};
 std::array<std::atomic<std::uint64_t>,bins> histogram{};
};
inline std::array<Stats,count> metrics{};
inline std::uint64_t now(){LARGE_INTEGER v{};QueryPerformanceCounter(&v);return std::uint64_t(v.QuadPart);}
inline void record(Metric m,std::uint64_t elapsed){
 auto& s=metrics[unsigned(m)];s.calls.fetch_add(1,std::memory_order_relaxed);s.ticks.fetch_add(elapsed,std::memory_order_relaxed);
 auto previous=s.maximum.load(std::memory_order_relaxed);
 while(previous<elapsed&&!s.maximum.compare_exchange_weak(previous,elapsed,std::memory_order_relaxed)){}
 unsigned bin=0;for(auto v=elapsed;v>1&&bin+1<bins;v>>=1)++bin;
 s.histogram[bin].fetch_add(1,std::memory_order_relaxed);
}
struct Scope {
 Metric metric;std::uint64_t start;bool stopped=false;
 explicit Scope(Metric value):metric(value),start(now()){}
 void stop(){if(!stopped){stopped=true;record(metric,now()-start);}}
 ~Scope(){stop();}
};
inline void event(Metric m){record(m,0);}
inline std::string report(){
 static constexpr const char* names[]={"EntityCapture","ModuleFrame","ModuleTick","TankEngineObserver","TankStudioObserver","FPB","DrawFieldReads","DrawBaseDecodes","DrawDispatch","RigCacheMiss"};
 LARGE_INTEGER frequency{};QueryPerformanceFrequency(&frequency);
 if(frequency.QuadPart<=0)return {};
 const double ms=1000.0/double(frequency.QuadPart);
 std::ostringstream out;out<<"VISUAL_PERF (5s approximate; nested metrics not additive)";
 for(unsigned i=0;i<count;++i){
  auto& s=metrics[i];const auto n=s.calls.exchange(0),t=s.ticks.exchange(0),peak=s.maximum.exchange(0);
  std::array<std::uint64_t,bins> samples{};std::uint64_t total=0;
  for(unsigned b=0;b<bins;++b){samples[b]=s.histogram[b].exchange(0);total+=samples[b];}
  if(!n)continue;
  out<<" ["<<names[i]<<" n="<<n;
  if(i==unsigned(Metric::DrawDispatch)||i==unsigned(Metric::RigMiss)){out<<"]";continue;}
  const auto threshold=(total*99+99)/100;std::uint64_t cumulative=0;unsigned b=0;
  for(;b+1<bins;++b){cumulative+=samples[b];if(cumulative>=threshold)break;}
  const auto upper=b+1==bins?peak:std::uint64_t(1)<<(b+1);
  out<<" totalMs="<<double(t)*ms<<" meanMs="<<double(t)*ms/double(n)<<" p99UpperMs="<<double(upper)*ms<<" maxMs="<<double(peak)*ms<<"]";
 }
 return out.str();
}
#else
struct Scope {explicit Scope(Metric) noexcept{} void stop()noexcept{}};
inline void event(Metric) noexcept{}
#endif
}
