#pragma once
#include <string>
#include <string_view>
#include <vector>
namespace cineforge {
struct CreatureCapability {
 std::string kind;
 std::vector<std::string> behaviors;
 std::vector<std::string> actions;
 bool animated=false;
};
inline const std::vector<CreatureCapability>& default_creatures(){
 static const std::vector<CreatureCapability> values{
  {"dragon",{"guard","patrol","idle"},{"move","face","breath","roar","takeoff","land"},true}
 };
 return values;
}
inline const CreatureCapability* find_creature(std::string_view kind){
 for(const auto& c:default_creatures())if(c.kind==kind)return &c;
 return nullptr;
}
}
