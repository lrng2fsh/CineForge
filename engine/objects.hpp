#pragma once
#include "movie_ir.hpp"
#include <map>
namespace cineforge {
struct ObjectIR { std::string id; Vec3 position; std::string owner; };
struct ObjectEvent { unsigned tick; std::string kind,object,actor,recipient; };
struct ObjectSample { std::string id,owner; Vec3 position; };
inline std::vector<std::vector<ObjectSample>> compile_objects(const std::vector<SceneSample>& frames,const std::vector<ObjectIR>& objects,std::vector<ObjectEvent> events){
 if(frames.empty()||objects.size()>128||events.size()>10000)throw std::invalid_argument("object bounds");
 std::map<std::string,ObjectSample> state;
 std::set<std::string> actor_ids;
 for(auto& a:frames.front().actors)actor_ids.insert(a.id);
 for(auto& o:objects){
  if(o.id.empty()||o.id.size()>64||!finite(o.position)||!state.emplace(o.id,ObjectSample{o.id,o.owner,o.position}).second)throw std::invalid_argument("object");
  if(!o.owner.empty()&&!actor_ids.count(o.owner))throw std::invalid_argument("object owner not present: "+o.owner);
 }
 std::stable_sort(events.begin(),events.end(),[](auto& a,auto& b){return a.tick<b.tick;});
 if(!events.empty()&&events.back().tick>=frames.size())throw std::invalid_argument("event time");
 std::vector<std::vector<ObjectSample>> out;size_t next=0;
 auto near=[](Vec3 a,Vec3 b){return std::hypot(a.x-b.x,a.z-b.z)<=1.5&&std::abs(a.y-b.y)<=1.5;};
 for(size_t t=0;t<frames.size();++t){
 auto actor=[&](const std::string& id)->const ActorSample&{for(auto& a:frames[t].actors)if(a.id==id)return a;throw std::invalid_argument("actor");};
 auto hand=[&](const std::string& id){auto& a=actor(id);return Vec3{a.position.x+0.35*std::cos(a.yaw),a.position.y+1.0,a.position.z-0.35*std::sin(a.yaw)};};
 for(auto& [id,o]:state)if(!o.owner.empty())o.position=hand(o.owner);
 std::set<std::string> changed;
 while(next<events.size()&&events[next].tick==t){
 auto& e=events[next++];auto it=state.find(e.object);
 if(it==state.end()||!changed.insert(e.object).second)throw std::invalid_argument("object event");
 auto& o=it->second;auto& a=actor(e.actor);
 if(!a.visible)throw std::invalid_argument("object event actor not visible");
 if(e.kind=="pickup"&&o.owner.empty()&&near(a.position,o.position)){o.owner=e.actor;o.position=hand(e.actor);}
 else if(e.kind=="drop"&&o.owner==e.actor){o.owner.clear();o.position={a.position.x+0.55*std::cos(a.yaw),a.position.y+0.15,a.position.z-0.55*std::sin(a.yaw)};}
 else if(e.kind=="exchange"&&o.owner==e.actor&&e.recipient!=e.actor){
  auto& recipient=actor(e.recipient);
  if(!recipient.visible)throw std::invalid_argument("object event actor not visible");
  if(!near(a.position,recipient.position))throw std::invalid_argument("invalid object interaction");
  o.owner=e.recipient;o.position=hand(e.recipient);
 }
 else throw std::invalid_argument("invalid object interaction");
 }
 std::vector<ObjectSample> sample;for(auto& [id,o]:state)sample.push_back(o);out.push_back(std::move(sample));
 }return out;
}
}
