#pragma once
#include "dango/source_entities.hpp"
namespace visual::drawcontext {
// Each nested Studio invocation owns its own stack context. Failed reads are
// memoized too; the cache never grants identity or pose validation.
struct Field {
 enum class State { Unread, Valid, Failed };
 State state=State::Unread;std::uint32_t value=0;
 bool read(std::uint32_t address,std::uint32_t& out){
  if(state==State::Unread)state=source_entities::wire::load(source_entities::reader,address,value)?State::Valid:State::Failed;
  if(state!=State::Valid)return false;out=value;return true;
 }
};
struct Context {const void* info;Field header,renderable;};
inline thread_local Context* current=nullptr;
struct Scope {
 Context own;Context* previous;
 explicit Scope(const void* info):own{info,{},{}},previous(current){current=&own;}
 ~Scope(){current=previous;}
 Scope(const Scope&)=delete;Scope& operator=(const Scope&)=delete;
};
inline bool read(const void* info,unsigned offset,std::uint32_t& out){
 if(!info)return false;
 auto address=std::uint32_t(reinterpret_cast<std::uintptr_t>(info))+offset;
 if(current&&current->info==info){
  if(offset==0)return current->header.read(address,out);
  if(offset==24)return current->renderable.read(address,out);
 }
 return source_entities::wire::load(source_entities::reader,address,out);
}
}
