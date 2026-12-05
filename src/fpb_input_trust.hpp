#pragma once
namespace visual::firstperson::inputtrust {
// Raw layout and query authority are deliberately independent. In a
// redirected environment even two raw zeros cannot assert effective first.
enum class QueryState { Invalid, Unavailable, Redirected, ModifiedCode, Original };
inline const char* label(QueryState state) noexcept {
 switch(state){
 case QueryState::Original:return "original";
 case QueryState::Redirected:return "redirected";
 case QueryState::ModifiedCode:return "modified-code";
 case QueryState::Unavailable:return "unavailable";
 default:return "invalid";
 }
}
inline bool binary(int v) noexcept {return v==0||v==1;}
inline int consensus(int a,int b) noexcept {return binary(a)&&a==b?a:-1;}
// Experimental single-local-player fallback: a known active slot takes
// precedence. Both raw bytes must be valid; zeros never grant FPB.
inline bool rawVeto(int verified,int slot0,int slot1,int active=-1) noexcept {
 if(verified!=-1||!binary(slot0)||!binary(slot1))return false;
 if(active==0||active==1)return (active==0?slot0:slot1)==1;
 return slot0==1;
}
inline bool authoritative(QueryState state) noexcept {return state==QueryState::Original;}
inline int trusted(QueryState state,int value) noexcept {
 return authoritative(state)&&binary(value)?value:-1;
}
inline QueryState classify(bool layout,bool readSlot,bool originalTarget,bool executable,bool originalCode) noexcept {
 if(!layout)return QueryState::Invalid;
 if(!readSlot)return QueryState::Unavailable;
 if(!originalTarget)return QueryState::Redirected;
 if(!executable)return QueryState::Unavailable;
 return originalCode?QueryState::Original:QueryState::ModifiedCode;
}
}
