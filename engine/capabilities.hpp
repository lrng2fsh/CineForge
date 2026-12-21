#pragma once
#include "movie_ir.hpp"
#include <map>
#include <functional>
namespace cineforge {
struct ActionIR { std::string kind,actor; unsigned begin,end; Vec3 destination; std::string target{}; };
class CapabilityRegistry {
 using Handler=std::function<void(const ActionIR&,MovieIR&)>;
 std::map<std::string,Handler> handlers;
public:
 void add(std::string name,Handler handler){
 if(name.empty()||!handler||!handlers.emplace(name,std::move(handler)).second)throw std::invalid_argument("capability registration");
 }
 void expand(const ActionIR& action,MovieIR& movie)const{
 auto it=handlers.find(action.kind);if(it==handlers.end())throw std::invalid_argument("unknown capability");
 it->second(action,movie);
 }
 std::vector<std::string> names()const{std::vector<std::string> out;for(auto& entry:handlers)out.push_back(entry.first);return out;}
};
inline CapabilityRegistry default_capabilities(){
 CapabilityRegistry r;
 r.add("move",[](const ActionIR& a,MovieIR& m){m.moves.push_back({a.actor,a.begin,a.end,a.destination,"walk"});});
 r.add("run",[](const ActionIR& a,MovieIR& m){m.moves.push_back({a.actor,a.begin,a.end,a.destination,"run"});});
 r.add("face",[](const ActionIR& a,MovieIR& m){m.poses.push_back({a.actor,a.kind,a.begin,a.end,a.destination});});
 r.add("wave",[](const ActionIR& a,MovieIR& m){m.poses.push_back({a.actor,a.kind,a.begin,a.end,a.destination});});
 for(auto kind:{"nod","shake"})r.add(kind,[](const ActionIR& a,MovieIR& m){m.poses.push_back({a.actor,a.kind,a.begin,a.end,a.destination});});
 r.add("expression",[](const ActionIR& a,MovieIR& m){m.poses.push_back({a.actor,"expression",a.begin,a.end,a.destination,"",a.target});});
 r.add("gaze",[](const ActionIR& a,MovieIR& m){m.poses.push_back({a.actor,"gaze",a.begin,a.end,a.destination,a.target,"neutral"});});
 for(auto kind:{"draw_sword","strike","block","dodge"})r.add(kind,[](const ActionIR& a,MovieIR& m){m.combat.push_back({a.kind,a.actor,a.target,a.begin,a.end});});
 for(auto kind:{"jump","fall","recover"})r.add(kind,[](const ActionIR& a,MovieIR& m){m.air.push_back({a.actor,a.kind,a.begin,a.end});});
 for(auto kind:{"enter","exit"}){
  auto name=std::string(kind);
  r.add(name,[name](const ActionIR& a,MovieIR& m){
   int side=0;
   if(a.target=="left")side=-1;
   else if(a.target=="right")side=1;
   else if(a.target.empty()||a.target=="auto"){
    auto it=std::find_if(m.actors.begin(),m.actors.end(),[&](const auto& actor){return actor.id==a.actor;});
    if(it==m.actors.end())throw std::invalid_argument("presence actor");
    side=it->start.x<=0?-1:1;
   }else throw std::invalid_argument("presence side must be left, right or auto");
   m.presence.push_back({a.actor,name,a.begin,a.end,side});
  });
 }
 return r;
}
}
