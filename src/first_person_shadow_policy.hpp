#pragma once
#include <cstdint>
namespace visual::firstperson::shadow {
struct Entry {std::uint32_t renderable,metadata;};
static_assert(sizeof(Entry)==8);
inline bool exclude(Entry* entries,int& count,std::uint32_t body){
 if(!body||!entries||count<=0||count>4096)return false;
 int out=0;
 for(int i=0;i<count;++i){
  if(entries[i].renderable==body)continue;
  if(out!=i)entries[out]=entries[i];
  ++out;
 }
 if(out==count)return false;
 count=out;return true;
}
}
