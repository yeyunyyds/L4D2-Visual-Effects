#pragma once
#include <cstdint>
namespace dango::inventory {
struct ClassIdentity {
 uint32_t entity=0,serial=0,networkable=0,cls=0;
 uint64_t generation=0,tick=0;
 bool matches(uint32_t e,uint32_t s,uint32_t n,uint64_t g,uint64_t now)const{
  return cls&&entity==e&&serial==s&&networkable==n&&generation==g&&now>=tick&&now-tick<1000;
 }
};
}
