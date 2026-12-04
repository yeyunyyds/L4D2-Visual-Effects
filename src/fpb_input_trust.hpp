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
