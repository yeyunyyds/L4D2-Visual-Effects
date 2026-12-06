#include "native_view_policy.hpp"
#include "entity_identity_cache.hpp"
#include <cassert>
int main(){
 using visual::nativecontext::Agreement;
 Agreement a;a.reset(1);
 for(unsigned i=1;i<=23;++i){a.observe(i,true);a.observe(i,true);assert(!a.trusted());}
 a.observe(24,true);assert(a.trusted());a.observe(25,false);assert(!a.trusted());
 for(unsigned i=26;i<100;++i){a.observe(i,true);}
 assert(!a.trusted());
 a.reset(1);assert(!a.trusted());a.reset(2);assert(!a.blocked&&a.matches==0);
 dango::inventory::ClassIdentity c{1,2,3,4,5,1000};
 assert(c.matches(1,2,3,5,1999));assert(!c.matches(1,2,3,5,2000));
 assert(!c.matches(1,3,3,5,1001));assert(!c.matches(1,2,4,5,1001));
 assert(!c.matches(2,2,3,5,1001));assert(!c.matches(1,2,3,6,1001));
 assert(!c.matches(1,2,3,5,999));c.cls=0;assert(!c.matches(1,2,3,5,1001));
}
