#pragma once
#include <cstdint>
#include <optional>
namespace visual::firstperson::identitypolicy {
enum Failure : unsigned {
 NoRecord=1u<<0, WrongClass=1u<<1, TeamMissing=1u<<2, WrongTeam=1u<<3,
 HealthMissing=1u<<4, Dead=1u<<5, LifeMissing=1u<<6, NotAlive=1u<<7,
 Dormant=1u<<8
};
enum class Model { Missing, Invalid, Ordinary, ExtendedCandidate };
inline Model model(std::optional<int> index) noexcept {
 if(!index)return Model::Missing;
 if(*index>0)return Model::Ordinary;
 return *index<=-2?Model::ExtendedCandidate:Model::Invalid;
}
inline unsigned actor(bool present,bool player,std::optional<int> team,
 std::optional<int> health,std::optional<std::uint8_t> life,std::optional<bool> dormant) noexcept {
 if(!present)return NoRecord;
 unsigned mask=player?0u:unsigned(WrongClass);
 if(!team)mask|=TeamMissing;else if(*team!=2)mask|=WrongTeam;
 if(!health)mask|=HealthMissing;else if(*health<=0)mask|=Dead;
 if(!life)mask|=LifeMissing;else if(*life!=0)mask|=NotAlive;
 if(dormant.value_or(false))mask|=Dormant;
 return mask;
}
inline bool incomplete(unsigned mask,Model kind) noexcept {
 return (mask&(NoRecord|WrongClass|TeamMissing|HealthMissing|LifeMissing))!=0 ||
        kind==Model::Missing;
}
inline bool recent(std::uint64_t now,std::uint64_t then,std::uint64_t limit) noexcept {
 return then!=0&&now>=then&&now-then<=limit;
}
inline bool ready(Model kind,bool nativeEvidence) noexcept {
 return kind==Model::Ordinary||(kind==Model::ExtendedCandidate&&nativeEvidence);
}
}
