#pragma once
#include "core.hpp"
#include "animation.hpp"
#include "assets.hpp"
#include <string>
#include <map>
#include <set>
#include <cmath>
#include <stdexcept>
#include <algorithm>
namespace cineforge {
struct ActorIR { std::string id; Vec3 start; bool sword=false,zombie=false,downed=false; std::string role="hero"; };
struct MoveIR { std::string actor; unsigned begin,end; Vec3 destination; std::string style="walk"; };
struct PoseIR { std::string actor,kind; unsigned begin,end; Vec3 value; std::string target=""; std::string expression="neutral"; };
struct CombatIR { std::string kind,actor,target; unsigned begin,end; };
struct AirIR { std::string actor,kind; unsigned begin,end; };
struct PresenceIR { std::string actor,kind; unsigned begin,end; int side=1; };
struct FadeIR { unsigned begin,end; double from=1,to=0; Color color{0,0,0}; };
struct MovieIR { unsigned version=1,fps=30,ticks=120; std::vector<ActorIR> actors; std::vector<MoveIR> moves; std::vector<PoseIR> poses; std::vector<CombatIR> combat{}; std::vector<AirIR> air{}; std::vector<PresenceIR> presence{}; std::vector<FadeIR> fades{}; };
struct ActorSample {
 std::string id,role="hero"; Vec3 position; double gait; double yaw=0,wave=0; bool sword=false,zombie=false;
 double swing=0,guard=0,dodge=0,reaction=0,draw=0,advance=0;
 PoseChannels pose{};
 bool running=false,jumping=false,downed=false;
 bool visible=true; double presence_x=0;
 std::string attachment="none";
};
struct SceneSample { std::vector<ActorSample> actors; Vec3 camera,target; double fade=0; Color fade_color{0,0,0}; };
inline bool finite(Vec3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&std::abs(p.x)<=10000&&std::abs(p.y)<=10000&&std::abs(p.z)<=10000;}
struct DownInterval { unsigned begin,end; };
inline void validate(const MovieIR& m){
 if(m.version!=1||m.fps<1||m.fps>120||m.ticks<1||m.ticks>100000||m.actors.empty()||m.actors.size()>64||m.moves.size()>10000||m.poses.size()>10000||m.air.size()>256)throw std::invalid_argument("movie bounds");
 std::set<std::string> ids;
 for(auto& a:m.actors)if(a.id.empty()||!ids.insert(a.id).second||!finite(a.start)||std::abs(a.start.y)>1e-9||!valid_identifier(a.role))throw std::invalid_argument("actor");
 if(m.presence.size()>256)throw std::invalid_argument("presence bounds");
 std::map<std::string,std::vector<PresenceIR>> presenceByActor;
 for(auto& p:m.presence){
  if(!ids.count(p.actor)||p.begin>=p.end||p.end>m.ticks||(p.kind!="enter"&&p.kind!="exit")||(p.side!=-1&&p.side!=1))
   throw std::invalid_argument("invalid presence action");
  presenceByActor[p.actor].push_back(p);
 }
 for(auto& [id,list]:presenceByActor){
  std::stable_sort(list.begin(),list.end(),[](auto& a,auto& b){return a.begin<b.begin;});
  for(size_t i=0;i<list.size();++i)
   if(i&&(list[i].begin<list[i-1].end||list[i].kind==list[i-1].kind))
    throw std::invalid_argument("presence actions must alternate without overlap");
 }
 auto presenceOverlaps=[&](const std::string& id,unsigned begin,unsigned end){
  auto it=presenceByActor.find(id);if(it==presenceByActor.end())return false;
  for(auto& e:it->second)if(begin<e.end&&e.begin<end)return true;
  return false;
 };
 for(auto& x:m.moves)if(!ids.count(x.actor)||x.begin>=x.end||x.end>m.ticks||!finite(x.destination)||std::abs(x.destination.y)>1e-9||(x.style!="walk"&&x.style!="run"))throw std::invalid_argument("move");
 for(auto& p:m.poses){
  if(!ids.count(p.actor)||p.begin>=p.end||p.end>m.ticks||!finite(p.value)||
     (p.kind!="face"&&p.kind!="wave"&&p.kind!="expression"&&p.kind!="gaze"&&p.kind!="nod"&&p.kind!="shake"))throw std::invalid_argument("pose");
  if(p.kind=="expression"){
   (void)expression_channel(p.expression);
   if(p.value.x<0||p.value.x>1)throw std::invalid_argument("expression intensity");
  }
  if((p.kind=="nod"||p.kind=="shake")&&(p.value.x<0||p.value.x>1||p.end-p.begin<6||p.end-p.begin>4*m.fps))
    throw std::invalid_argument("gesture intensity or duration");
   if(p.kind=="gaze"&&(!ids.count(p.target)||p.target==p.actor))throw std::invalid_argument("gaze target");
 }
 for(size_t i=0;i<m.poses.size();++i)for(size_t j=0;j<i;++j){auto& a=m.poses[i];auto& b=m.poses[j];if(a.actor==b.actor&&a.kind==b.kind&&a.begin<b.end&&b.begin<a.end)throw std::invalid_argument("overlapping poses");}
 for(size_t i=0;i<m.moves.size();++i)for(size_t j=0;j<i;++j){auto& a=m.moves[i];auto& b=m.moves[j];if(a.actor==b.actor&&a.begin<b.end&&b.begin<a.end)throw std::invalid_argument("overlapping moves");}
 auto overlaps=[](unsigned a,unsigned b,unsigned c,unsigned d){return a<d&&c<b;};
 if(m.fades.size()>64)throw std::invalid_argument("fade bounds");
 for(size_t i=0;i<m.fades.size();++i){
  auto& f=m.fades[i];
  if(f.begin>=f.end||f.end>m.ticks+1||!std::isfinite(f.from)||!std::isfinite(f.to)||f.from<0||f.from>1||f.to<0||f.to>1||!valid_color(f.color))
   throw std::invalid_argument("invalid fade");
  for(size_t j=0;j<i;++j)if(overlaps(f.begin,f.end,m.fades[j].begin,m.fades[j].end))throw std::invalid_argument("overlapping fades");
 }
 // Bounded ground speed per actor and ground-level actor overlap along the
 // piecewise-linear trajectory (including stationary actors and gaps).
 {
  std::map<std::string,std::vector<MoveIR>> byActor;
  for(auto& x:m.moves)byActor[x.actor].push_back(x);
  for(auto& [id,list]:byActor){
   std::stable_sort(list.begin(),list.end(),[](auto& a,auto& b){return a.begin<b.begin;});
   Vec3 position=std::find_if(m.actors.begin(),m.actors.end(),[&](auto& a){return a.id==id;})->start;
   for(auto& x:list){
    double seconds=double(x.end-x.begin)/double(m.fps);
    double speed=std::hypot(x.destination.x-position.x,x.destination.z-position.z)/seconds;
    double bound=x.style=="run"?6.0:4.0;
    if(!std::isfinite(speed)||speed>bound+1e-9)throw std::invalid_argument("move speed exceeds bound");
    position=x.destination;
   }
  }
  if(m.actors.size()>1){
   std::vector<unsigned> times{0,m.ticks};
   for(auto& x:m.moves){times.push_back(x.begin);times.push_back(x.end);}
   std::sort(times.begin(),times.end());times.erase(std::unique(times.begin(),times.end()),times.end());
   auto at=[&](const ActorIR& a,unsigned t)->Vec3{
    auto it=byActor.find(a.id);if(it==byActor.end()||it->second.empty())return a.start;
    auto& list=it->second;
    auto next=std::upper_bound(list.begin(),list.end(),t,[](unsigned tick,const MoveIR& move){return tick<move.begin;});
    if(next==list.begin())return a.start;
    auto cur=std::prev(next);
    if(t>=cur->end)return cur->destination;
    Vec3 from=cur==list.begin()?a.start:std::prev(cur)->destination;
    double u=double(t-cur->begin)/double(cur->end-cur->begin);
    return {from.x+(cur->destination.x-from.x)*u,from.y+(cur->destination.y-from.y)*u,from.z+(cur->destination.z-from.z)*u};
   };
   constexpr double minGap=0.25;
   for(size_t k=0;k+1<times.size();++k){
    unsigned t0=times[k],t1=times[k+1];
    std::vector<Vec3> p0(m.actors.size()),p1(m.actors.size());
    for(size_t i=0;i<m.actors.size();++i){p0[i]=at(m.actors[i],t0);p1[i]=at(m.actors[i],t1);}
    for(size_t i=0;i<m.actors.size();++i)for(size_t j=0;j<i;++j){
     double ax=p0[i].x-p0[j].x,az=p0[i].z-p0[j].z;
     double dx=(p1[i].x-p0[i].x)-(p1[j].x-p0[j].x),dz=(p1[i].z-p0[i].z)-(p1[j].z-p0[j].z);
     double den=dx*dx+dz*dz;
     double u=den>0?std::clamp(-(ax*dx+az*dz)/den,0.0,1.0):0.0;
     if(std::hypot(ax+dx*u,az+dz*u)<minGap-1e-9)throw std::invalid_argument("actor overlap");
    }
   }
  }
 }
 // Airborne/downed state and intervals.
 std::map<std::string,std::vector<AirIR>> airByActor;
 for(auto& a:m.air){
  if(!ids.count(a.actor)||a.begin>=a.end||a.end>m.ticks||
     (a.kind!="jump"&&a.kind!="fall"&&a.kind!="recover")||
     a.end-a.begin<6||
     (a.kind=="jump"?a.end-a.begin>2*m.fps:a.end-a.begin>5*m.fps)||
     presenceOverlaps(a.actor,a.begin,a.end))
   throw std::invalid_argument("invalid air action");
  airByActor[a.actor].push_back(a);
 }
 std::map<std::string,std::vector<DownInterval>> downIntervals;
 for(auto& actor:m.actors){
  auto& events=airByActor[actor.id];
  std::stable_sort(events.begin(),events.end(),[](auto& a,auto& b){return a.begin<b.begin;});
  for(size_t i=0;i<events.size();++i)for(size_t j=0;j<i;++j)
   if(overlaps(events[i].begin,events[i].end,events[j].begin,events[j].end))throw std::invalid_argument("overlapping air actions");
  bool downed=actor.downed,open=downed;unsigned openBegin=0;
  for(auto& e:events){
   if(e.kind=="jump"){
    if(downed)throw std::invalid_argument("downed actor cannot jump");
   }else if(e.kind=="fall"){
    if(downed)throw std::invalid_argument("fall while already downed");
    downed=true;open=true;openBegin=e.begin;
   }else{
    if(!downed)throw std::invalid_argument("recover requires downed state");
    downed=false;
    if(open){downIntervals[actor.id].push_back({openBegin,e.end});open=false;}
   }
  }
  if(open)downIntervals[actor.id].push_back({openBegin,m.ticks+1});
 }
 auto airOverlaps=[&](const std::string& id,unsigned begin,unsigned end){auto it=airByActor.find(id);if(it==airByActor.end())return false;for(auto& e:it->second)if(overlaps(begin,end,e.begin,e.end))return true;return false;};
 auto downOverlaps=[&](const std::string& id,unsigned begin,unsigned end){auto it=downIntervals.find(id);if(it==downIntervals.end())return false;for(auto& d:it->second)if(overlaps(begin,end,d.begin,d.end))return true;return false;};
 for(auto& x:m.moves){
  if(presenceOverlaps(x.actor,x.begin,x.end))throw std::invalid_argument("move conflicts with presence action");
  if(airOverlaps(x.actor,x.begin,x.end))throw std::invalid_argument("move conflicts with air action");
  if(downOverlaps(x.actor,x.begin,x.end))throw std::invalid_argument("downed actor cannot move");
 }
 for(auto& p:m.poses){
  if(p.kind!="face"&&presenceOverlaps(p.actor,p.begin,p.end))throw std::invalid_argument("pose conflicts with presence action");
  if(p.kind=="wave"&&airOverlaps(p.actor,p.begin,p.end))throw std::invalid_argument("gesture conflicts with air action");
  if(p.kind=="wave"&&downOverlaps(p.actor,p.begin,p.end))throw std::invalid_argument("downed actor cannot gesture");
 }
 if(m.combat.size()>256)throw std::invalid_argument("combat bounds");
 for(size_t i=0;i<m.combat.size();++i){
  auto& c=m.combat[i];bool draw=c.kind=="draw_sword";
  if(!ids.count(c.actor)||c.begin>=c.end||c.end>m.ticks||c.end-c.begin<6||
     (!draw&&(c.kind!="strike"&&c.kind!="block"&&c.kind!="dodge"))||
     (draw?!c.target.empty():(!ids.count(c.target)||c.target==c.actor)))
   throw std::invalid_argument("invalid combat action");
  if(presenceOverlaps(c.actor,c.begin,c.end)||(!c.target.empty()&&presenceOverlaps(c.target,c.begin,c.end)))
   throw std::invalid_argument("combat conflicts with presence action");
  auto involved=[&](const std::string& id){return id==c.actor||id==c.target;};
  for(auto& move:m.moves)if(involved(move.actor)&&overlaps(c.begin,c.end,move.begin,move.end))throw std::invalid_argument("combat requires stationary actors");
  for(auto& pose:m.poses)if(pose.kind=="wave"&&involved(pose.actor)&&overlaps(c.begin,c.end,pose.begin,pose.end))throw std::invalid_argument("combat conflicts with wave");
  for(auto& id:{c.actor,c.target}){
   if(id.empty())continue;
   if(airOverlaps(id,c.begin,c.end))throw std::invalid_argument("combat conflicts with air action");
   if(downOverlaps(id,c.begin,c.end))throw std::invalid_argument("combat conflicts with downed actor");
  }
  for(size_t j=0;j<i;++j){auto& d=m.combat[j];if((involved(d.actor)||(!d.target.empty()&&involved(d.target)))&&overlaps(c.begin,c.end,d.begin,d.end))throw std::invalid_argument("overlapping combat");}
 }
}
namespace detail {
inline double combat_smooth(double u){u=std::clamp(u,0.0,1.0);return u*u*(3.0-2.0*u);}
// Authored exchange phase curves: anticipation, fast strike/contact, readable
// follow-through/recoil and a settle that reaches exact zero at the window end.
inline double attack_swing_phase(double u){
 u=std::clamp(u,0.0,1.0);
 if(u<0.30)return combat_smooth(u/0.30);
 if(u<0.38)return 1.0;
 if(u<0.48){double p=(u-0.38)/0.10;return 1.0-2.0*(p*p);}
 if(u<0.60)return -1.0;
 return -(1.0-combat_smooth((u-0.60)/0.40));
}
inline double attack_advance_phase(double u,double lunge){
 lunge=std::max(0.0,lunge);
 if(lunge<=0.0)return 0.0;
 double back=std::min(0.03,lunge*0.25);
 u=std::clamp(u,0.0,1.0);
 if(u<0.30)return -back*combat_smooth(u/0.30);
 if(u<0.42)return -back+(lunge+back)*combat_smooth((u-0.30)/0.12);
 if(u<0.52)return lunge;
 if(u<0.78)return lunge*(1.0-combat_smooth((u-0.52)/0.26));
 return 0.0;
}
inline double guard_phase(double u){
 u=std::clamp(u,0.0,1.0);
 if(u<0.05)return 0.0;
 if(u<0.24)return combat_smooth((u-0.05)/0.19);
 if(u<0.62)return 1.0;
 return 1.0-combat_smooth((u-0.62)/0.38);
}
inline double dodge_phase(double u){
 u=std::clamp(u,0.0,1.0);
 if(u<0.12)return 0.0;
 if(u<0.36)return combat_smooth((u-0.12)/0.24);
 if(u<0.56)return 1.0;
 return 1.0-combat_smooth((u-0.56)/0.44);
}
inline double reaction_phase(double u){
 u=std::clamp(u,0.0,1.0);
 if(u<0.44)return 0.0;
 if(u<0.52)return combat_smooth((u-0.44)/0.08);
 if(u<0.66)return 1.0;
 return 1.0-combat_smooth((u-0.66)/0.34);
}
inline PoseChannels compose_legacy_pose(const ActorSample& s,const PoseLayer* airborne=nullptr,const PoseLayer* defeat=nullptr,const PoseLayer* look=nullptr,const PoseLayer* expression=nullptr){
 PoseCompositor layers;
 const bool zombie=s.zombie;
 const double gait=s.gait;
 const double arm_scale=s.running?1.25:1.0;
 const double leg_scale=s.running?1.05:1.0;
 double left_arm=zombie?-1.35+gait*0.22:gait*arm_scale;
 double right_arm=zombie?-1.35-gait*0.16:-gait*arm_scale;
 double left_leg=zombie?gait*0.55:gait*leg_scale;
 double right_leg=zombie?-gait*0.55:-gait*leg_scale;
 double torso_roll=zombie?gait*0.12:0.0;
 double torso_pitch=s.running?(zombie?0.12:0.16):0.0;
 {
  PoseLayer locomotion;
  locomotion.kind=PoseLayerKind::Locomotion;locomotion.source=s.running?"run":"walk";
  locomotion.mask=pose_mask({PoseChannel::Gait,PoseChannel::LeftArmPitch,PoseChannel::RightArmPitch,PoseChannel::LeftLegPitch,PoseChannel::RightLegPitch,PoseChannel::TorsoPitch,PoseChannel::TorsoRoll});
  locomotion.pose[PoseChannel::Gait]=gait;
  locomotion.pose[PoseChannel::LeftArmPitch]=left_arm;
  locomotion.pose[PoseChannel::RightArmPitch]=right_arm;
  locomotion.pose[PoseChannel::LeftLegPitch]=left_leg;
  locomotion.pose[PoseChannel::RightLegPitch]=right_leg;
  locomotion.pose[PoseChannel::TorsoPitch]=torso_pitch;
  locomotion.pose[PoseChannel::TorsoRoll]=torso_roll;
  layers.apply(locomotion);
 }
 {
  PoseLayer facing;
  facing.kind=PoseLayerKind::Facing;facing.source="facing";
  facing.mask=pose_mask({PoseChannel::Yaw});
  facing.pose[PoseChannel::Yaw]=s.yaw;
  layers.apply(facing);
 }
 if(s.wave!=0.0){
  left_arm-=s.wave;
  PoseLayer gesture;
  gesture.kind=PoseLayerKind::Gesture;gesture.source="wave";gesture.additive=true;
  gesture.mask=pose_mask({PoseChannel::LeftArmPitch});
  gesture.pose[PoseChannel::LeftArmPitch]=-s.wave;
  layers.apply(gesture);
 }
 double left_arm_roll=0.0,right_arm_roll=0.0,root_x=0.0,root_z=s.advance;
 const bool swing=std::abs(s.swing)>0.001;
 if(s.sword)right_arm-=0.25;
 if(swing){
  right_arm=-1.8*std::max(s.swing,0.0)-1.15*std::max(-s.swing,0.0);
  right_arm_roll=-0.45*std::abs(s.swing);
  torso_pitch=-0.15*s.swing;
 }
 if(s.draw>0){right_arm-=1.0*s.draw;right_arm_roll+=0.35*s.draw;}
 if(s.guard>0){
  left_arm=-1.45*s.guard;right_arm=-1.45*s.guard;
  left_arm_roll=0.35*s.guard;right_arm_roll=-0.35*s.guard;
  left_leg-=0.22*s.guard;right_leg+=0.18*s.guard;
  root_z-=0.03*s.guard;
 }
 if(s.dodge>0){
  torso_roll+=0.42*s.dodge;root_x+=0.22*s.dodge;root_z-=0.04*s.dodge;
  left_leg-=0.25*s.dodge;right_leg+=0.25*s.dodge;
 }
 if(s.reaction>0){
  torso_pitch-=0.45*s.reaction;left_arm-=0.55*s.reaction;right_arm-=0.55*s.reaction;
  left_leg+=0.16*s.reaction;right_leg-=0.16*s.reaction;
  root_z-=0.10*s.reaction;
 }
 if(s.sword||swing||s.draw>0||s.guard>0||s.dodge>0||s.reaction>0||std::abs(s.advance)>0.001){
  PoseLayer combat;
  combat.kind=PoseLayerKind::Combat;combat.source="combat_or_equipment";
  combat.mask=pose_mask({PoseChannel::RootX,PoseChannel::RootZ,PoseChannel::TorsoPitch,PoseChannel::TorsoRoll,
   PoseChannel::LeftArmPitch,PoseChannel::LeftArmRoll,PoseChannel::RightArmPitch,PoseChannel::RightArmRoll,
   PoseChannel::LeftLegPitch,PoseChannel::LeftLegRoll,PoseChannel::RightLegPitch,PoseChannel::RightLegRoll});
  combat.pose[PoseChannel::RootX]=root_x;
  combat.pose[PoseChannel::RootZ]=root_z;
  combat.pose[PoseChannel::TorsoPitch]=torso_pitch;
  combat.pose[PoseChannel::TorsoRoll]=torso_roll;
  combat.pose[PoseChannel::LeftArmPitch]=left_arm;
  combat.pose[PoseChannel::LeftArmRoll]=left_arm_roll;
  combat.pose[PoseChannel::RightArmPitch]=right_arm;
  combat.pose[PoseChannel::RightArmRoll]=right_arm_roll;
  combat.pose[PoseChannel::LeftLegPitch]=left_leg;
  combat.pose[PoseChannel::LeftLegRoll]=0.0;
  combat.pose[PoseChannel::RightLegPitch]=right_leg;
  combat.pose[PoseChannel::RightLegRoll]=0.0;
  layers.apply(combat);
 }
 if(airborne)layers.apply(*airborne);
 if(defeat)layers.apply(*defeat);
 if(look)layers.apply(*look);
 if(expression)layers.apply(*expression);
 return layers.finish();
}
}
inline std::vector<SceneSample> compile_movie(const MovieIR& m){
 validate(m); auto moves=m.moves;
 std::stable_sort(moves.begin(),moves.end(),[](auto& a,auto& b){return a.begin<b.begin;});
 std::vector<SceneSample> out;out.reserve(m.ticks+1);
 for(unsigned t=0;t<=m.ticks;++t){
 SceneSample f{}; Vec3 lo{1e20,1e20,1e20},hi{-1e20,-1e20,-1e20};
 for(auto& a:m.actors){Vec3 p=a.start;double gait=0,yaw=0,wave=0;bool running=false;
 for(auto& x:moves){if(x.actor!=a.id||t<x.begin)continue;
 if(x.destination.x!=p.x||x.destination.z!=p.z)yaw=std::atan2(x.destination.x-p.x,x.destination.z-p.z);
 if(t>=x.end){p=x.destination;continue;}
 double u=double(t-x.begin)/(x.end-x.begin);
 p={p.x+(x.destination.x-p.x)*u,p.y+(x.destination.y-p.y)*u,p.z+(x.destination.z-p.z)*u};
 if(x.style=="run"){gait=0.72*std::sin(double(t-x.begin)/m.fps*18.0);running=true;}
 else gait=0.45*std::sin(double(t-x.begin)/m.fps*12);
 break;}
 unsigned latest=0;bool facing=false;
 for(auto& q:m.poses)if(q.actor==a.id&&t>=q.begin){
 if(q.kind=="face"&&(!facing||q.begin>=latest)){yaw=q.value.x;latest=q.begin;facing=true;}
 if(q.kind=="wave"&&t<q.end)wave=std::sin(3.141592653589793*double(t-q.begin)/(q.end-q.begin))*(1.2+0.3*std::sin(double(t-q.begin)/m.fps*16));
 }
 ActorSample sample;sample.id=a.id;sample.role=a.role;sample.position=p;sample.gait=gait;sample.yaw=yaw;sample.wave=wave;
 sample.sword=a.sword;sample.zombie=a.zombie;sample.running=running;
 f.actors.push_back(sample);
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
 struct FacingLock { std::string actor; unsigned base=0,begin=0,end=0; double yaw=0; };
 std::vector<FacingLock> facingLocks;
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
  // Forward lunge is a bounded visual root offset that never closes the valid
  // ground separation below 0.8 units; ground positions stay stationary.
  double lunge=std::min(0.12,std::max(0.0,distance-0.8)*0.5);
  double yaw=std::atan2(b.position.x-a.position.x,b.position.z-a.position.z);
  double defenderYaw=std::atan2(a.position.x-b.position.x,a.position.z-b.position.z);
  for(unsigned t=c.begin;t<c.end;++t){
   double u=double(t-c.begin)/duration;
   auto& x=sample(t,attacker);auto& y=sample(t,defender);
   x.yaw=yaw;y.yaw=defenderYaw;
   x.swing=detail::attack_swing_phase(u);
   x.advance=detail::attack_advance_phase(u,lunge);
   if(c.kind=="block")y.guard=detail::guard_phase(u);
   else if(c.kind=="dodge")y.dodge=detail::dodge_phase(u);
   else y.reaction=detail::reaction_phase(u);
  }
  facingLocks.push_back({attacker,c.begin,c.begin,c.end,yaw});
  facingLocks.push_back({defender,c.begin,c.begin,c.end,defenderYaw});
 }
 // Combat facing persists after an exchange until a newer explicit facing or
 // movement event starts, so actors do not snap back to a stale direction.
 for(auto& lock:facingLocks){
  unsigned release=m.ticks+1;
  for(auto& q:m.poses)if(q.actor==lock.actor&&q.kind=="face"&&q.begin>lock.base)release=std::min(release,q.begin);
  for(auto& mv:m.moves)if(mv.actor==lock.actor&&mv.begin>lock.base)release=std::min(release,mv.begin);
  for(auto& other:facingLocks)if(&other!=&lock&&other.actor==lock.actor&&other.base>lock.base)release=std::min(release,other.begin);
  unsigned to=std::min(release,static_cast<unsigned>(out.size()));
  for(unsigned t=lock.end;t<to;++t)sample(t,lock.actor).yaw=lock.yaw;
 }
 std::map<std::string,std::vector<AirIR>> airByActor;
 for(auto& e:m.air)airByActor[e.actor].push_back(e);
 for(auto& [id,events]:airByActor)std::stable_sort(events.begin(),events.end(),[](auto& a,auto& b){return a.begin<b.begin;});
 std::map<std::string,std::vector<PresenceIR>> presenceByActor;
 for(auto& e:m.presence)presenceByActor[e.actor].push_back(e);
 for(auto& [id,events]:presenceByActor)std::stable_sort(events.begin(),events.end(),[](auto& a,auto& b){return a.begin<b.begin;});
 std::map<std::string,bool> initialDown;
 for(auto& a:m.actors)initialDown[a.id]=a.downed;
 struct TickState { bool jumpActive=false; double jumpRoot=0.0,tuck=0.0,settle=0.0; bool downed=false; double down=0.0; };
 for(unsigned t=0;t<=m.ticks;++t){
  auto& frame=out[t];
  std::vector<TickState> states(frame.actors.size());
  std::vector<bool> presenceActive(frame.actors.size(),false);
  std::map<std::string,size_t> index;
  for(size_t i=0;i<frame.actors.size();++i){
   auto& s=frame.actors[i]; index[s.id]=i;
   s.attachment=s.sword?"sword":"none";
   bool visible=true; double presence_x=0.0;
   auto presenceIt=presenceByActor.find(s.id);
   if(presenceIt!=presenceByActor.end()&&!presenceIt->second.empty()){
    const auto& events=presenceIt->second;
    if(events.front().kind=="enter")visible=false;
    for(const auto& e:events){
     if(t>=e.begin&&t<e.end)presenceActive[i]=true;
     double u=double(t-e.begin)/double(e.end-e.begin);
     if(e.kind=="enter"){
      if(t>=e.begin){
       visible=true;
       if(t<e.end){
        double p=u*u*(3.0-2.0*u);
        presence_x=e.side*4.0*(1.0-p);
        s.gait=0.45*std::sin(double(t-e.begin)/m.fps*12.0);
       }else presence_x=0.0;
      }
     }else{
      if(t>=e.end){visible=false;presence_x=0.0;}
      else if(t>=e.begin){
       visible=true;
       double p=u*u*(3.0-2.0*u);
       presence_x=e.side*4.0*p;
       s.gait=0.45*std::sin(double(t-e.begin)/m.fps*12.0);
      }
     }
    }
   }
   s.visible=visible;s.presence_x=presence_x;
   TickState st; bool downed=initialDown[s.id]; double down=downed?1.0:0.0;
   auto it=airByActor.find(s.id);
   if(it!=airByActor.end())for(auto& e:it->second){
    if(t<e.begin)continue;
    double u=double(t-e.begin)/double(e.end-e.begin);
    if(e.kind=="jump"){
     if(t<e.end){
      st.jumpActive=true;
      if(u<0.85){double v=u/0.85;double h=4.0*v*(1.0-v);if(h>st.jumpRoot)st.jumpRoot=h;st.tuck=std::sin(pi*v);if(h>1e-9)s.jumping=true;}
      if(u>=0.8)st.settle=std::sin(pi*(u-0.8)/0.2);
     }
    }else if(e.kind=="fall"){
     if(t<e.end){double p=u*u*(3.0-2.0*u);down=p;downed=true;}
     else{down=1.0;downed=true;}
    }else if(e.kind=="recover"){
     if(t<e.end){double p=1.0-u*u*(3.0-2.0*u);down=p;downed=true;}
     else{down=0.0;downed=false;}
    }
   }
   st.downed=downed;st.down=down;
   s.downed=downed;states[i]=st;
  }
  for(size_t i=0;i<frame.actors.size();++i)for(size_t j=0;j<i;++j){
   if(!frame.actors[i].visible||!frame.actors[j].visible||(!presenceActive[i]&&!presenceActive[j]))continue;
   double dx=(frame.actors[i].position.x+frame.actors[i].presence_x)-(frame.actors[j].position.x+frame.actors[j].presence_x);
   double dz=frame.actors[i].position.z-frame.actors[j].position.z;
   if(std::hypot(dx,dz)<0.5)throw std::invalid_argument("presence slide intersects another actor");
  }
  for(size_t i=0;i<frame.actors.size();++i){
   auto& s=frame.actors[i];const auto st=states[i];
   PoseLayer airLayer,defeatLayer,lookLayer,expressionLayer;
   bool hasAir=false,hasDefeat=false,hasExpression=false;
   if(st.jumpActive){
    airLayer.kind=PoseLayerKind::Airborne;airLayer.source="jump";hasAir=true;
    airLayer.mask=pose_mask({PoseChannel::RootY,PoseChannel::LeftLegPitch,PoseChannel::RightLegPitch,PoseChannel::LeftArmPitch,PoseChannel::RightArmPitch,PoseChannel::TorsoPitch});
    airLayer.pose[PoseChannel::RootY]=st.jumpRoot;
    airLayer.pose[PoseChannel::LeftArmPitch]=-0.35*st.tuck;
    airLayer.pose[PoseChannel::RightArmPitch]=-0.35*st.tuck;
    airLayer.pose[PoseChannel::LeftLegPitch]=-0.35*st.tuck-0.35*st.settle;
    airLayer.pose[PoseChannel::RightLegPitch]=-0.35*st.tuck-0.35*st.settle;
    airLayer.pose[PoseChannel::TorsoPitch]=0.08*st.tuck+0.10*st.settle;
   }
   if(st.downed||st.down>0){
    defeatLayer.kind=PoseLayerKind::Defeat;defeatLayer.source="fall_or_downed";hasDefeat=true;
    defeatLayer.mask=pose_mask({PoseChannel::RootY,PoseChannel::TorsoPitch,PoseChannel::TorsoRoll,PoseChannel::LeftArmPitch,PoseChannel::RightArmPitch,PoseChannel::LeftLegPitch,PoseChannel::RightLegPitch});
    defeatLayer.pose[PoseChannel::RootY]=-0.05*st.down;
    defeatLayer.pose[PoseChannel::TorsoPitch]=1.35*st.down;
    defeatLayer.pose[PoseChannel::TorsoRoll]=0.22*st.down;
    defeatLayer.pose[PoseChannel::LeftArmPitch]=-0.55*st.down;
    defeatLayer.pose[PoseChannel::RightArmPitch]=-0.55*st.down;
    defeatLayer.pose[PoseChannel::LeftLegPitch]=0.12*st.down;
    defeatLayer.pose[PoseChannel::RightLegPitch]=-0.12*st.down;
   }
   // Head look/gaze target resolution (clamped to head/gaze channel bounds)
   // plus deterministic per-actor idle blink.
   double head_yaw=0.0,head_pitch=0.0,head_roll=0.0,gaze_x=0.0,gaze_y=0.0;
   for(auto& q:m.poses)if(q.actor==s.id&&q.kind=="gaze"&&t>=q.begin&&t<q.end){
    auto target=index.find(q.target);if(target==index.end())throw std::invalid_argument("gaze target");
    const auto& ts=frame.actors[target->second];const auto& tst=states[target->second];
    if(!ts.visible)throw std::invalid_argument("gaze target not visible");
    double dx=ts.position.x-s.position.x,dz=ts.position.z-s.position.z;
    double dist=std::hypot(dx,dz);
    if(dist<0.05)throw std::invalid_argument("gaze target too close");
    double delta=std::remainder(std::atan2(dx,dz)-s.yaw,2*pi);
    if(std::abs(delta)>2.4)throw std::invalid_argument("gaze target out of range");
    auto contract=role_contract(s.role);
    double yaw_limit=std::clamp(contract.head_yaw_limit,1e-6,channel_info(PoseChannel::HeadYaw).maximum);
    double pitch_limit=std::clamp(contract.head_pitch_limit,1e-6,channel_info(PoseChannel::HeadPitch).maximum);
    head_yaw=std::clamp(delta,-yaw_limit,yaw_limit);
    gaze_x=std::clamp(delta/yaw_limit,-1.0,1.0);
    double observer_y=st.downed?0.6:1.5,target_y=tst.downed?0.6:1.5;
    double pitch=std::atan2(observer_y-target_y,dist);
    head_pitch=std::clamp(pitch,-pitch_limit,pitch_limit);
    gaze_y=std::clamp(pitch/pitch_limit,-1.0,1.0);
   }
   for(auto& q:m.poses)if(q.actor==s.id&&t>=q.begin&&t<q.end&&(q.kind=="nod"||q.kind=="shake")){
    double u=double(t-q.begin)/double(q.end-q.begin);
    double env=std::sin(pi*u);
    if(q.kind=="nod")head_pitch+=0.45*q.value.x*env;
    else head_yaw+=0.55*q.value.x*env*std::sin(2*pi*u);
   }
   lookLayer.kind=PoseLayerKind::Look;lookLayer.source="look_and_blink";
   lookLayer.mask=pose_mask({PoseChannel::HeadYaw,PoseChannel::HeadPitch,PoseChannel::HeadRoll,PoseChannel::GazeX,PoseChannel::GazeY,PoseChannel::Blink});
   lookLayer.pose[PoseChannel::HeadYaw]=head_yaw;
   lookLayer.pose[PoseChannel::HeadPitch]=head_pitch;
   lookLayer.pose[PoseChannel::HeadRoll]=head_roll;
   lookLayer.pose[PoseChannel::GazeX]=gaze_x;
   lookLayer.pose[PoseChannel::GazeY]=gaze_y;
   lookLayer.pose[PoseChannel::Blink]=deterministic_blink(s.id,t,m.fps);
   // Bounded semantic expression with smooth fade in/out inside its window.
   for(auto& q:m.poses)if(q.actor==s.id&&q.kind=="expression"&&t>=q.begin&&t<q.end){
    auto channel=expression_channel(q.expression);
    unsigned dur=q.end-q.begin,local=t-q.begin;
    unsigned ramp=std::min(6u,std::max(1u,dur/4));
    double envelope=1.0;
    if(dur>=4){
     double up=std::clamp(double(local)/double(ramp),0.0,1.0);
     double down=std::clamp(double(dur-1-local)/double(ramp),0.0,1.0);
     envelope=std::min(up,down);envelope=envelope*envelope*(3.0-2.0*envelope);
    }
    double weight=std::clamp(envelope*q.value.x,0.0,1.0);
    if(weight>0.0){
     expressionLayer.kind=PoseLayerKind::Expression;expressionLayer.source=q.expression;
     expressionLayer.mask=pose_mask({PoseChannel::Happy,PoseChannel::Worried,PoseChannel::Angry,PoseChannel::Surprised,PoseChannel::Sad});
     if(channel!=PoseChannel::Count)expressionLayer.pose[channel]=weight;
     hasExpression=true;
    }
   }
   s.pose=apply_role_contract_pose(detail::compose_legacy_pose(s,hasAir?&airLayer:nullptr,hasDefeat?&defeatLayer:nullptr,&lookLayer,hasExpression?&expressionLayer:nullptr),s.role,st.downed);
  }
 }
 for(unsigned t=0;t<=m.ticks;++t){
  SceneSample& frame=out[t];
  frame.fade=0;frame.fade_color={0,0,0};
  for(auto& f:m.fades)if(t>=f.begin&&t<f.end){
   double span=double(f.end-f.begin);
   double u=span>1?double(t-f.begin)/(span-1.0):1.0;
   u=std::clamp(u,0.0,1.0);u=u*u*(3.0-2.0*u);
   frame.fade=f.from+(f.to-f.from)*u;frame.fade_color=f.color;
  }
 }
 return out;
}
}
