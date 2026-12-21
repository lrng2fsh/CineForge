#pragma once
#include "json.hpp"
#include "stage.hpp"
#include "story_document.hpp"
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <string_view>

namespace cineforge {
struct StoryEdit {
 std::string style,dialogue_mode,scene,time,weather;
 bool has_style()const{return !style.empty();}
 bool has_dialogue_mode()const{return !dialogue_mode.empty();}
 bool has_scene()const{return !scene.empty();}
 bool has_time()const{return !time.empty();}
 bool has_weather()const{return !weather.empty();}
 bool empty()const{return !has_style()&&!has_dialogue_mode()&&!has_time()&&!has_weather();}
};
inline bool contains_value(const std::vector<std::string>& values,const std::string& value){
 return std::find(values.begin(),values.end(),value)!=values.end();
}
inline std::string edit_story_json(std::string_view source,const StoryEdit& edit){
 if(edit.empty())throw std::invalid_argument("no story edits specified");
 if(edit.has_style()&&!contains_value(supported_visual_styles(),edit.style))throw std::invalid_argument("unsupported visual_style: "+edit.style);
 if(edit.has_dialogue_mode()&&edit.dialogue_mode!="both"&&edit.dialogue_mode!="audio"&&edit.dialogue_mode!="bubbles"&&edit.dialogue_mode!="none")
  throw std::invalid_argument("unsupported dialogue_mode: "+edit.dialogue_mode);
 if(edit.has_time()&&!contains_value(supported_times(),edit.time))throw std::invalid_argument("unsupported time: "+edit.time);
 if(edit.has_weather()&&!contains_value(supported_weather(),edit.weather))throw std::invalid_argument("unsupported weather: "+edit.weather);
 (void)resolve_story_document(parse_json(source));
 auto doc=parse_json(source);
 bool matched=!edit.has_scene();
 std::set<std::string> scene_ids;
 for(auto& scene:doc.at("scenes").items){
  const std::string id=scene.at("id").text;
  if(!scene_ids.insert(id).second)throw std::invalid_argument("duplicate scene id: "+id);
  if(edit.has_scene()&&id!=edit.scene)continue;
  matched=true;
  if(edit.has_style())scene.set("visual_style",Json::string_value(edit.style));
  if(edit.has_dialogue_mode())scene.set("dialogue_mode",Json::string_value(edit.dialogue_mode));
  if(edit.has_time()||edit.has_weather()){
   Json world=Json::object();
   if(scene.has("world")){
    if(scene.at("world").kind!=Json::Kind::Object)throw std::invalid_argument("scene world must be an object");
    world=scene.at("world");
   }
   if(edit.has_time())world.set("time",Json::string_value(edit.time));
   if(edit.has_weather())world.set("weather",Json::string_value(edit.weather));
   scene.set("world",std::move(world));
  }
 }
 if(!matched)throw std::invalid_argument("unknown scene: "+edit.scene);
 (void)resolve_story_document(doc);
 return write_json(doc);
}
inline std::size_t array_size(const Json& scene,std::string_view key){
 auto* value=scene.find(key);
 if(!value||value->kind!=Json::Kind::Array)return 0;
 return value->items.size();
}
inline std::string story_info_json(std::string_view source){
 auto doc=resolve_story_document(parse_json(source));
 if(doc.at("scenes").kind!=Json::Kind::Array||doc.at("scenes").items.empty())throw std::invalid_argument("story has no scenes");
 std::map<std::string,std::string> actor_roles;
 const Json* root_appearances=doc.find("appearances");
 auto collect_roles=[&](const Json* appearances){
  if(!appearances||appearances->kind!=Json::Kind::Object)return;
  for(const auto& entry:appearances->fields){
   if(entry.second.kind!=Json::Kind::Object)continue;
   auto* role=entry.second.find("role");
   actor_roles[entry.first]=(role&&role->kind==Json::Kind::String)?role->text:"hero";
  }
 };
 collect_roles(root_appearances);
 std::set<std::string> styles;
 unsigned long long total_ticks=0,total_frames=0;
 std::size_t total_actions=0,total_dialogue=0,total_objects=0,total_shots=0,total_fades=0,total_music=0,total_sfx=0;
 Json scenarios=Json::array();
 for(const auto& scene:doc.at("scenes").items){
  const std::string id=scene.at("id").text;
  const std::string location=scene.at("location").text;
  unsigned ticks=json_integer(scene.at("ticks"),"ticks",0,18000);
  unsigned frames=ticks+1;
  total_ticks+=ticks;total_frames+=frames;
  std::string biome="forest",time="day",weather="clear",style="voxel",dialogue_mode="both";
  bool fog=false;
  if(const Json* world=scene.find("world");world&&world->kind==Json::Kind::Object){
   if(const Json* v=world->find("biome");v&&v->kind==Json::Kind::String)biome=v->text;
   if(const Json* v=world->find("time");v&&v->kind==Json::Kind::String)time=v->text;
   if(const Json* v=world->find("weather");v&&v->kind==Json::Kind::String)weather=v->text;
   if(const Json* v=world->find("fog");v&&v->kind==Json::Kind::Bool)fog=v->boolean;
  }
  if(const Json* v=scene.find("visual_style");v&&v->kind==Json::Kind::String)style=v->text;
  if(const Json* v=scene.find("dialogue_mode");v&&v->kind==Json::Kind::String)dialogue_mode=v->text;
  styles.insert(style);
  if(!root_appearances)collect_roles(scene.find("appearances"));
  auto count=array_size(scene,"actions");
  auto dialogue=array_size(scene,"dialogue");
  auto objects=array_size(scene,"objects");
  auto shots=array_size(scene,"shots");
  auto fades=array_size(scene,"fades");
  auto sfx=array_size(scene,"sfx");
  total_actions+=count;total_dialogue+=dialogue;total_objects+=objects;total_shots+=shots;total_fades+=fades;total_sfx+=sfx;
  if(scene.has("music"))++total_music;
  Json entry=Json::object();
  entry.set("id",Json::string_value(id));
  entry.set("location",Json::string_value(location));
  entry.set("biome",Json::string_value(biome));
  entry.set("time",Json::string_value(time));
  entry.set("weather",Json::string_value(weather));
  entry.set("fog",Json::boolean_value(fog));
  entry.set("visual_style",Json::string_value(style));
  entry.set("dialogue_mode",Json::string_value(dialogue_mode));
  entry.set("ticks",Json::number(ticks));
  entry.set("frames",Json::number(frames));
  entry.set("actions",Json::number(static_cast<double>(count)));
  entry.set("dialogue",Json::number(static_cast<double>(dialogue)));
  entry.set("objects",Json::number(static_cast<double>(objects)));
  entry.set("shots",Json::number(static_cast<double>(shots)));
  entry.set("fades",Json::number(static_cast<double>(fades)));
  entry.set("sfx",Json::number(static_cast<double>(sfx)));
  Json cast=Json::array();
  if(const Json* actors=scene.find("actors");actors&&actors->kind==Json::Kind::Array){
   for(const auto& actor:actors->items){
    if(actor.kind==Json::Kind::Object&&actor.has("id"))cast.items.push_back(Json::string_value(actor.at("id").text));
   }
  }
  entry.set("actors",std::move(cast));
  scenarios.items.push_back(std::move(entry));
 }
 Json actors=Json::array();
 for(const auto& [id,role]:actor_roles){
  Json entry=Json::object();
  entry.set("id",Json::string_value(id));
  entry.set("role",Json::string_value(role));
  actors.items.push_back(std::move(entry));
 }
 Json style_list=Json::array();
 for(const auto& style:styles)style_list.items.push_back(Json::string_value(style));
 Json out=Json::object();
 out.set("schema",Json::string_value("cineforge.story-info.v1"));
 out.set("story_schema",Json::string_value(doc.has("schema")?doc.at("schema").text:std::string{}));
 out.set("scenes",Json::number(static_cast<double>(doc.at("scenes").items.size())));
 out.set("fps",Json::number(30));
 out.set("total_ticks",Json::number(static_cast<double>(total_ticks)));
 out.set("total_frames",Json::number(static_cast<double>(total_frames)));
 out.set("duration_seconds",Json::number(static_cast<double>(total_frames)/30.0));
 out.set("actors",std::move(actors));
 out.set("visual_styles",std::move(style_list));
 out.set("actions",Json::number(static_cast<double>(total_actions)));
 out.set("dialogue",Json::number(static_cast<double>(total_dialogue)));
 out.set("objects",Json::number(static_cast<double>(total_objects)));
 out.set("shots",Json::number(static_cast<double>(total_shots)));
 out.set("fades",Json::number(static_cast<double>(total_fades)));
 out.set("music_scenes",Json::number(static_cast<double>(total_music)));
 out.set("sfx",Json::number(static_cast<double>(total_sfx)));
 out.set("scene_list",std::move(scenarios));
 return write_json(out);
}
}
