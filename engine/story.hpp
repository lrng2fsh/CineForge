#pragma once
#include "objects.hpp"
#include "director.hpp"
#include <string_view>
namespace cineforge {
inline constexpr std::string_view kStorySchema="cineforge.story.v1";
struct StoryScene { std::string id,location; MovieIR movie; std::vector<ObjectIR> objects; std::vector<ObjectEvent> events; std::vector<DialogueCue> dialogue; };
struct StoryClip { std::string id,location; std::vector<SceneSample> frames; std::vector<std::vector<ObjectSample>> objects; };
struct StorySpot { Vec3 position{0,0,0}; double yaw=0; };
struct StoryActorState {
 bool seen=false,zombie=false,sword=false,downed=false,visible=true;
 std::map<std::string,StorySpot> spots;
};
struct StoryObjectState {
 bool seen=false;
 std::string owner;
 std::map<std::string,Vec3> spots;
};
struct StoryContinuity {
 std::map<std::string,StoryActorState> actors;
 std::map<std::string,StoryObjectState> objects;
};
inline void apply_story_actor_state(StoryContinuity& continuity,const std::string& location,MovieIR& movie){
 if(movie.actors.size()>64)throw std::invalid_argument("actor bounds");
 std::map<std::string,std::pair<unsigned,std::string>> firstPresence;
 for(auto& event:movie.presence){
  auto found=firstPresence.find(event.actor);
  if(found==firstPresence.end()||event.begin<found->second.first)firstPresence[event.actor]={event.begin,event.kind};
 }
 for(auto& actor:movie.actors){
  auto& state=continuity.actors[actor.id];
  bool firstEnter=firstPresence.count(actor.id)&&firstPresence.at(actor.id).second=="enter";
  if(state.seen){
   if(!state.visible&&!firstEnter)throw std::invalid_argument("hidden actor requires enter action: "+actor.id);
   if(state.visible&&firstEnter)throw std::invalid_argument("present actor requires exit before enter: "+actor.id);
   actor.sword=state.sword;
   actor.downed=state.downed;
   actor.zombie=state.zombie;
  }else{
   state.sword=actor.sword;
   state.downed=actor.downed;
   state.zombie=actor.zombie;
  }
  auto spot=state.spots.find(location);
  if(spot!=state.spots.end()){
   actor.start=spot->second.position;
   bool explicit_facing=false;
   for(auto& pose:movie.poses)if(pose.actor==actor.id&&pose.kind=="face"&&pose.begin==0){explicit_facing=true;break;}
   if(!explicit_facing){
    if(movie.poses.size()>=10000)throw std::invalid_argument("pose bounds");
    movie.poses.push_back({actor.id,"face",0,1,{spot->second.yaw,0,0}});
   }
  }
  state.seen=true;
 }
}
inline void apply_story_object_state(StoryContinuity& continuity,const std::string& location,const std::set<std::string>& presentActors,std::vector<ObjectIR>& objects){
 for(auto& object:objects){
  auto& state=continuity.objects[object.id];
  if(state.seen){
   if(!state.owner.empty()){
    if(!object.owner.empty()&&object.owner!=state.owner)
     throw std::invalid_argument("object ownership requires a transfer event: "+object.id);
    object.owner=state.owner;
   }else if(!object.owner.empty()){
    throw std::invalid_argument("object ownership requires a transfer event: "+object.id);
   }else{
    auto spot=state.spots.find(location);
    if(spot==state.spots.end())
     throw std::invalid_argument("unowned object cannot move locations without being carried: "+object.id);
    object.position=spot->second;
   }
  }
  if(!object.owner.empty()&&!presentActors.count(object.owner))
   throw std::invalid_argument("object owner not present in scene: "+object.owner);
  state.seen=true;
 }
}
inline void commit_story_actor_state(StoryContinuity& continuity,const std::string& location,const std::vector<SceneSample>& frames){
 if(frames.empty())throw std::invalid_argument("story frame bounds");
 for(auto& actor:frames.back().actors){
  auto& state=continuity.actors[actor.id];
  state.seen=true;
  state.sword=actor.sword;
  state.downed=actor.downed;
  state.zombie=actor.zombie;
  state.visible=actor.visible;
  state.spots[location]={actor.position,actor.yaw};
 }
}
inline void commit_story_object_state(StoryContinuity& continuity,const std::string& location,const std::vector<ObjectSample>& samples){
 for(auto& sample:samples){
  auto& state=continuity.objects[sample.id];
  state.seen=true;
  state.owner=sample.owner;
  state.spots[location]=sample.position;
 }
}
inline std::vector<StoryClip> compile_story(std::vector<StoryScene> scenes){
 if(scenes.empty()||scenes.size()>128)throw std::invalid_argument("story bounds");
 std::set<std::string> ids;
 unsigned fps=scenes.front().movie.fps;
 StoryContinuity continuity;
 std::vector<StoryClip> out;
 for(auto& scene:scenes){
  if(scene.id.empty()||scene.location.empty()||!ids.insert(scene.id).second||scene.movie.fps!=fps)throw std::invalid_argument("scene");
  apply_story_actor_state(continuity,scene.location,scene.movie);
  std::set<std::string> presentActors;
  for(auto& actor:scene.movie.actors)presentActors.insert(actor.id);
  apply_story_object_state(continuity,scene.location,presentActors,scene.objects);
  auto frames=compile_movie(scene.movie);
  direct_shots(frames,plan_shots(scene.movie,scene.dialogue));
  auto samples=compile_objects(frames,scene.objects,scene.events);
  commit_story_actor_state(continuity,scene.location,frames);
  commit_story_object_state(continuity,scene.location,samples.back());
  out.push_back({scene.id,scene.location,std::move(frames),std::move(samples)});
 }
 return out;
}
}
