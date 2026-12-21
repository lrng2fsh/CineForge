#pragma once
#include "shots.hpp"
namespace cineforge {
struct DialogueCue { unsigned begin,end; std::string actor; };
struct ActionShotCandidate { unsigned begin,end; std::string kind,actor; double score; unsigned blend; };
inline std::vector<ActionShotCandidate> score_action_shots(const MovieIR& movie){
 validate(movie);
 std::vector<ActionShotCandidate> out;
 auto add=[&](unsigned begin,unsigned end,std::string kind,std::string actor,double base){
  if(kind=="wide"||begin>=end||end>movie.ticks+1)return;
  for(auto& c:movie.combat)if(begin<c.end&&c.begin<end)return;
  double duration=double(end-begin)/double(movie.fps);
  double score=base+std::min(2.0,duration*0.1);
  unsigned blend=std::min(8u,std::max(0u,(end-begin)/4u));
  out.push_back({begin,end,std::move(kind),std::move(actor),score,blend});
 };
 for(auto& p:movie.poses){
  if(p.kind=="wave"||p.kind=="nod"||p.kind=="shake")add(p.begin,p.end,"medium",p.actor,2.0);
  else if(p.kind=="expression")add(p.begin,p.end,"close",p.actor,3.0);
  else if(p.kind=="gaze")add(p.begin,p.end,"medium",p.actor,2.5);
 }
 for(auto& a:movie.air)if(a.kind=="fall"||a.kind=="recover")add(a.begin,a.end,"reaction",a.actor,3.2);
 std::stable_sort(out.begin(),out.end(),[](const auto& a,const auto& b){
  if(a.score!=b.score)return a.score>b.score;
  if(a.begin!=b.begin)return a.begin<b.begin;
  if(a.actor!=b.actor)return a.actor<b.actor;
  return a.kind<b.kind;
 });
 return out;
}
inline std::vector<ShotIR> plan_shots(const MovieIR& movie,std::vector<DialogueCue> cues){
 validate(movie);
 for(auto& c:cues)if(c.begin>=c.end||c.end>movie.ticks+1||std::none_of(movie.actors.begin(),movie.actors.end(),[&](auto& a){return a.id==c.actor;}))throw std::invalid_argument("dialogue cue");
 std::stable_sort(cues.begin(),cues.end(),[](auto& a,auto& b){return a.begin<b.begin;});
 std::vector<ShotIR> out;
 unsigned cursor=0,minimum=std::max(1u,movie.fps/2);
 auto emit=[&](unsigned end,std::string kind,std::string actor){if(end>cursor){out.push_back({cursor,end,kind,actor,0});cursor=end;}};
 for(auto& c:cues){
  if(c.end<=cursor)continue;
  if(c.begin>cursor&&c.begin-cursor>=minimum)emit(c.begin,"wide","");
  unsigned end=std::min(movie.ticks+1,std::max(c.end,cursor+minimum));
  emit(end,"medium",c.actor);
 }
 if(cursor<movie.ticks+1){
  if(movie.actors.size()>1&&!cues.empty()&&movie.ticks+1-cursor>=minimum){
   auto listener=std::find_if(movie.actors.begin(),movie.actors.end(),[&](auto& a){return a.id!=cues.back().actor;});
   if(listener!=movie.actors.end())emit(std::min(movie.ticks+1,cursor+movie.fps),"reaction",listener->id);
  }
  emit(movie.ticks+1,"wide","");
 }
 // Action-aware shots replace background wide intervals; dialogue/reaction framing
 // and higher-scoring overlapping actions keep priority.
 auto overlay_wide=[&](unsigned begin,unsigned end,const std::string& kind,const std::string& actor,unsigned blend){
  if(begin>=end||kind=="wide")return;
  std::vector<ShotIR> next;
  for(auto& shot:out){
   if(shot.kind!="wide"||shot.end<=begin||shot.begin>=end){next.push_back(shot);continue;}
   unsigned a=std::max(shot.begin,begin),b=std::min(shot.end,end);
   if(shot.begin<a){auto prefix=shot;prefix.end=a;next.push_back(prefix);}
   next.push_back({a,b,kind,actor,blend});
   if(b<shot.end){auto suffix=shot;suffix.begin=b;next.push_back(suffix);}
  }
  out=std::move(next);
 };
 for(auto& candidate:score_action_shots(movie))overlay_wide(candidate.begin,candidate.end,candidate.kind,candidate.actor,candidate.blend);
 // Preserve dialogue framing outside exchanges; guarantee a wide two-person view during combat.
 for(auto& c:movie.combat){
  std::vector<ShotIR> split;
  for(auto& shot:out){
   if(shot.end<=c.begin||shot.begin>=c.end||shot.kind=="wide"){split.push_back(shot);continue;}
   if(shot.begin<c.begin)split.push_back({shot.begin,c.begin,shot.kind,shot.actor,0});
   split.push_back({std::max(shot.begin,c.begin),std::min(shot.end,c.end),"wide","",0});
   if(shot.end>c.end)split.push_back({c.end,shot.end,shot.kind,shot.actor,0});
  }
  out=std::move(split);
 }
 // Auto-planned focused cuts between different subjects are hard cuts; a
 // camera blend between two actors can sweep through another actor's body.
 for(size_t i=1;i<out.size();++i){
  if(out[i].kind!="wide"&&out[i-1].kind!="wide"&&out[i].actor!=out[i-1].actor)out[i].blend=0;
 }
 return out;
}
}
