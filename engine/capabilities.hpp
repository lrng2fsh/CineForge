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
 r.add("expression",[](const ActionIR& a,MovieIR& m){m.poses.push_back({a.actor,"expression",a.begin,a.end,a.destination,"",a.target});});
 r.add("gaze",[](const ActionIR& a,MovieIR& m){m.poses.push_back({a.actor,"gaze",a.begin,a.end,a.destination,a.target,"neutral"});});
 for(auto kind:{"draw_sword","strike","block","dodge"})r.add(kind,[](const ActionIR& a,MovieIR& m){m.combat.push_back({a.kind,a.actor,a.target,a.begin,a.end});});
 for(auto kind:{"jump","fall","recover"})r.add(kind,[](const ActionIR& a,MovieIR& m){m.air.push_back({a.actor,a.kind,a.begin,a.end});});
 return r;
}
}
