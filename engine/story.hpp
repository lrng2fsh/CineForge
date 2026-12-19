#pragma once
#include "objects.hpp"
#include "director.hpp"
namespace cineforge {
struct StoryScene { std::string id,location; MovieIR movie; std::vector<ObjectIR> objects; std::vector<ObjectEvent> events; std::vector<DialogueCue> dialogue; };
struct StoryClip { std::string id,location; std::vector<SceneSample> frames; std::vector<std::vector<ObjectSample>> objects; };
inline std::vector<StoryClip> compile_story(std::vector<StoryScene> scenes){
 if(scenes.empty()||scenes.size()>128)throw std::invalid_argument("story bounds");
 std::set<std::string> ids;
 std::map<std::string,Vec3> actors;
 std::map<std::string,bool> swords;
 std::map<std::string,ObjectSample> objects;
 std::string location;
 std::vector<StoryClip> out;
 unsigned fps=scenes.front().movie.fps;
 for(auto& s:scenes){
 if(s.id.empty()||s.location.empty()||!ids.insert(s.id).second||s.movie.fps!=fps)throw std::invalid_argument("scene");
 bool same=s.location==location;
 if(same){
 for(auto& a:s.movie.actors)if(actors.count(a.id)){a.start=actors.at(a.id);a.sword=swords.at(a.id);}
 for(auto& o:s.objects)if(objects.count(o.id)){
 auto& previous=objects.at(o.id);
 if(!previous.owner.empty())throw std::invalid_argument("held object requires explicit scene transfer");
 o.position=previous.position;
 }
 }else{actors.clear();swords.clear();objects.clear();}
 auto frames=compile_movie(s.movie);
 direct_shots(frames,plan_shots(s.movie,s.dialogue));
 auto samples=compile_objects(frames,s.objects,s.events);
 for(auto& a:frames.back().actors){actors[a.id]=a.position;swords[a.id]=a.sword;}
 for(auto& o:samples.back())objects[o.id]=o;
 location=s.location;
 out.push_back({s.id,s.location,std::move(frames),std::move(samples)});
 }
 return out;
}
}
