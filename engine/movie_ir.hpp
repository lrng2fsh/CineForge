#pragma once
#include "core.hpp"
#include <string>
#include <set>
#include <cmath>
#include <stdexcept>
#include <algorithm>
namespace cineforge {
struct ActorIR { std::string id; Vec3 start; bool sword=false,zombie=false; };
struct MoveIR { std::string actor; unsigned begin,end; Vec3 destination; };
struct PoseIR { std::string actor,kind; unsigned begin,end; Vec3 value; };
struct CombatIR { std::string kind,actor,target; unsigned begin,end; };
struct MovieIR { unsigned version=1,fps=30,ticks=120; std::vector<ActorIR> actors; std::vector<MoveIR> moves; std::vector<PoseIR> poses; std::vector<CombatIR> combat{}; };
struct ActorSample { std::string id; Vec3 position; double gait; double yaw=0,wave=0; bool sword=false,zombie=false; double swing=0,guard=0,dodge=0,reaction=0,draw=0; };
struct SceneSample { std::vector<ActorSample> actors; Vec3 camera,target; };
inline bool finite(Vec3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&std::abs(p.x)<=10000&&std::abs(p.y)<=10000&&std::abs(p.z)<=10000;}
inline void validate(const MovieIR& m){
 if(m.version!=1||m.fps<1||m.fps>120||m.ticks<1||m.ticks>100000||m.actors.empty()||m.actors.size()>64||m.moves.size()>10000)throw std::invalid_argument("movie bounds");
 std::set<std::string> ids;
 for(auto& a:m.actors)if(a.id.empty()||!ids.insert(a.id).second||!finite(a.start))throw std::invalid_argument("actor");
 for(auto& x:m.moves)if(!ids.count(x.actor)||x.begin>=x.end||x.end>m.ticks||!finite(x.destination))throw std::invalid_argument("move");
 for(auto& p:m.poses)if(!ids.count(p.actor)||p.begin>=p.end||p.end>m.ticks||!finite(p.value)||(p.kind!="face"&&p.kind!="wave"))throw std::invalid_argument("pose");
 for(size_t i=0;i<m.poses.size();++i)for(size_t j=0;j<i;++j){auto& a=m.poses[i];auto& b=m.poses[j];if(a.actor==b.actor&&a.kind==b.kind&&a.begin<b.end&&b.begin<a.end)throw std::invalid_argument("overlapping poses");}
 for(size_t i=0;i<m.moves.size();++i)for(size_t j=0;j<i;++j){auto& a=m.moves[i];auto& b=m.moves[j];if(a.actor==b.actor&&a.begin<b.end&&b.begin<a.end)throw std::invalid_argument("overlapping moves");}
 if(m.combat.size()>256)throw std::invalid_argument("combat bounds");
 auto overlaps=[](unsigned a,unsigned b,unsigned c,unsigned d){return a<d&&c<b;};
 for(size_t i=0;i<m.combat.size();++i){
  auto& c=m.combat[i];bool draw=c.kind=="draw_sword";
  if(!ids.count(c.actor)||c.begin>=c.end||c.end>m.ticks||c.end-c.begin<6||
     (!draw&&(c.kind!="strike"&&c.kind!="block"&&c.kind!="dodge"))||
     (draw?!c.target.empty():(!ids.count(c.target)||c.target==c.actor)))
   throw std::invalid_argument("invalid combat action");
  auto involved=[&](const std::string& id){return id==c.actor||id==c.target;};
  for(auto& move:m.moves)if(involved(move.actor)&&overlaps(c.begin,c.end,move.begin,move.end))throw std::invalid_argument("combat requires stationary actors");
  for(auto& pose:m.poses)if(pose.kind=="wave"&&involved(pose.actor)&&overlaps(c.begin,c.end,pose.begin,pose.end))throw std::invalid_argument("combat conflicts with wave");
  for(size_t j=0;j<i;++j){auto& d=m.combat[j];if((involved(d.actor)||(!d.target.empty()&&involved(d.target)))&&overlaps(c.begin,c.end,d.begin,d.end))throw std::invalid_argument("overlapping combat");}
 }
}
inline std::vector<SceneSample> compile_movie(const MovieIR& m){
 validate(m); auto moves=m.moves;
 std::stable_sort(moves.begin(),moves.end(),[](auto& a,auto& b){return a.begin<b.begin;});
 std::vector<SceneSample> out;out.reserve(m.ticks+1);
 for(unsigned t=0;t<=m.ticks;++t){
 SceneSample f{}; Vec3 lo{1e20,1e20,1e20},hi{-1e20,-1e20,-1e20};
 for(auto& a:m.actors){Vec3 p=a.start;double gait=0,yaw=0,wave=0;
 for(auto& x:moves){if(x.actor!=a.id||t<x.begin)continue;
 if(x.destination.x!=p.x||x.destination.z!=p.z)yaw=std::atan2(x.destination.x-p.x,x.destination.z-p.z);
 if(t>=x.end){p=x.destination;continue;}
 double u=double(t-x.begin)/(x.end-x.begin);
 p={p.x+(x.destination.x-p.x)*u,p.y+(x.destination.y-p.y)*u,p.z+(x.destination.z-p.z)*u};
 gait=0.45*std::sin(double(t-x.begin)/m.fps*12);break;}
 unsigned latest=0;bool facing=false;
 for(auto& q:m.poses)if(q.actor==a.id&&t>=q.begin){
 if(q.kind=="face"&&(!facing||q.begin>=latest)){yaw=q.value.x;latest=q.begin;facing=true;}
 if(q.kind=="wave"&&t<q.end)wave=std::sin(3.141592653589793*double(t-q.begin)/(q.end-q.begin))*(1.2+0.3*std::sin(double(t-q.begin)/m.fps*16));
 }
 f.actors.push_back({a.id,p,gait,yaw,wave,a.sword,a.zombie});
 lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
 }
 f.target={(lo.x+hi.x)/2,(lo.y+hi.y)/2+0.9,(lo.z+hi.z)/2};
 f.camera={f.target.x,f.target.y+2,hi.z+std::max(4.0,hi.x-lo.x+2)};
 out.push_back(std::move(f));
 }
 auto combat=m.combat;
 std::stable_sort(combat.begin(),combat.end(),[](auto& a,auto& b){return a.begin<b.begin;});
 auto sample=[&](unsigned tick,const std::string& id)->ActorSample&{
  for(auto& a:out[tick].actors)if(a.id==id)return a;
  throw std::invalid_argument("combat actor");
 };
 constexpr double pi=3.141592653589793;
 auto pulse=[&](double u){return std::sin(pi*std::clamp(u,0.0,1.0));};
 for(auto& c:combat){
  unsigned duration=c.end-c.begin;
  if(c.kind=="draw_sword"){
   if(sample(c.begin,c.actor).sword)throw std::invalid_argument("sword already drawn");
   for(unsigned t=c.begin;t<c.end;++t)sample(t,c.actor).draw=pulse(double(t-c.begin)/duration);
   for(unsigned t=c.begin+duration/2;t<=m.ticks;++t)sample(t,c.actor).sword=true;
   continue;
  }
  // A block/dodge clause is one choreographed exchange: its target attacks.
  const auto& attacker=c.kind=="strike"?c.actor:c.target;
  const auto& defender=c.kind=="strike"?c.target:c.actor;
  auto& a=sample(c.begin,attacker);auto& b=sample(c.begin,defender);
  double distance=std::hypot(a.position.x-b.position.x,a.position.z-b.position.z);
  if(distance<0.8||distance>1.6||std::abs(a.position.y-b.position.y)>0.1)throw std::invalid_argument("combat actors must be 0.8-1.6 units apart on the same level");
  double yaw=std::atan2(b.position.x-a.position.x,b.position.z-a.position.z);
  for(unsigned t=c.begin;t<c.end;++t){
   double u=double(t-c.begin)/duration;
   auto& x=sample(t,attacker);auto& y=sample(t,defender);
   x.yaw=yaw;y.yaw=std::atan2(a.position.x-b.position.x,a.position.z-b.position.z);
   // Windup, forward stroke, recovery. Impact reaction only on a landed strike.
   x.swing=u<0.35?pulse(u/0.70):u<0.60?1.0-2.0*(u-0.35)/0.25:-1.0*(1.0-(u-0.60)/0.40);
   if(c.kind=="block")y.guard=pulse(u);
   else if(c.kind=="dodge")y.dodge=pulse(u);
   else if(u>=0.55)y.reaction=pulse((u-0.55)/0.45);
  }
 }
 return out;
}
}
