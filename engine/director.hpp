#pragma once
#include "shots.hpp"
namespace cineforge {
struct DialogueCue { unsigned begin,end; std::string actor; };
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
 return out;
}
}
