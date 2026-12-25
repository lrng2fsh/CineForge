#pragma once
#include "capabilities.hpp"
#include "creatures.hpp"
#include "json.hpp"
#include "stage.hpp"
#include "story.hpp"
#include "text_director.hpp"
#include <string>
#include <vector>

namespace cineforge {
struct PlannerCapabilities {
 std::string schema="cineforge.capabilities.v1";
 std::string story_schema{kStorySchema};
 std::vector<std::string> actions;
 std::vector<std::string> biomes,times,weather,visual_styles;
 std::vector<std::string> object_events{"pickup","drop","exchange"};
 std::vector<std::string> dialogue_modes{"both","audio","bubbles","none"};
 std::vector<std::string> planners{"local","chat-completions","action-file"};
 std::string normalizer="cineforge.script-normalizer.v1";
 std::vector<std::string> grammar_examples{
  "Scene in village named haven at dusk.","A zombie named Zed.","A villager named Ada.","An object named parcel near Ada.",
  "Ada meets Ben.","Ada approaches Ben.","Ada faces Ben.","Ada walks left.","Ada runs right.",
  "Ada jumps.","Ada falls.","Ada recovers.","Ada waves.","Ada nods.","Ada shakes head.","Ada waits.",
  "Ada says \"Hello!\".","Next scene.","Ada draws a sword.","Ada strikes Ben.","Ada blocks Ben.","Ada dodges Ben.",
  "Ada enters left.","Ada leaves right.","Ada picks up parcel.","Ada takes parcel.","Ada drops parcel.","Ada gives parcel to Ben.",
  "A dragon named Ember.","Ember flies left.","Ember breathes fire.","Ember attacks Brann."
 };
 unsigned max_actors=8,max_clauses=128,min_duration_seconds=2,max_duration_seconds=300;
};
inline PlannerCapabilities planner_capabilities(){
 PlannerCapabilities c;
 c.actions=default_capabilities().names();
 c.biomes=supported_biomes();
 c.times=supported_times();
 c.weather=supported_weather();
 c.visual_styles=supported_visual_styles();
 return c;
}
inline Json string_array(const std::vector<std::string>& values){
 Json out=Json::array();
 for(const auto& value:values)out.items.push_back(Json::string_value(value));
 return out;
}
inline Json capability_manifest_json_value(const PlannerCapabilities& c){
 Json out=Json::object();
 out.set("schema",Json::string_value(c.schema));
 out.set("story_schema",Json::string_value(c.story_schema));
 out.set("actions",string_array(c.actions));
 out.set("biomes",string_array(c.biomes));
 out.set("times",string_array(c.times));
 out.set("weather",string_array(c.weather));
 out.set("visual_styles",string_array(c.visual_styles));
 out.set("object_events",string_array(c.object_events));
 out.set("dialogue_modes",string_array(c.dialogue_modes));
 out.set("planners",string_array(c.planners));
 Json creatures=Json::array();
 for(const auto& cap:default_creatures()){
  Json entry=Json::object();
  entry.set("kind",Json::string_value(cap.kind));
  entry.set("behaviors",string_array(cap.behaviors));
  entry.set("actions",string_array(cap.actions));
  entry.set("animated",Json::boolean_value(cap.animated));
  creatures.items.push_back(std::move(entry));
 }
 out.set("creatures",std::move(creatures));
 out.set("normalizer",Json::string_value(c.normalizer));
 out.set("grammar_examples",string_array(c.grammar_examples));
 out.set("max_actors",Json::number(c.max_actors));
 out.set("max_clauses",Json::number(c.max_clauses));
 out.set("min_duration_seconds",Json::number(c.min_duration_seconds));
 out.set("max_duration_seconds",Json::number(c.max_duration_seconds));
 return out;
}
inline std::string capabilities_json(){
 return write_json(capability_manifest_json_value(planner_capabilities()));
}
struct ScriptValidation {
 bool ok=false;
 std::string error;
 unsigned scenes=0,actions=0,actors=0,objects=0,dialogue=0,frames=0;
};
inline ScriptValidation validate_script(std::string_view prompt,unsigned duration_seconds){
 ScriptValidation result;
 try{
  auto story=plan_text(prompt,duration_seconds);
  result.ok=true;
  result.scenes=static_cast<unsigned>(story.scenes.size());
  result.actors=static_cast<unsigned>(story.appearances.size());
  for(const auto& scene:story.scenes){
   result.actions+=static_cast<unsigned>(scene.actions.size());
   result.objects+=static_cast<unsigned>(scene.objects.size());
   result.dialogue+=static_cast<unsigned>(scene.dialogue.size());
   result.frames+=scene.movie.ticks+1;
  }
 }catch(const std::exception& error){
  result.ok=false;
  result.error=error.what();
 }
 return result;
}
inline Json script_validation_json_value(const ScriptValidation& result){
 Json out=Json::object();
 out.set("schema",Json::string_value("cineforge.script-validation.v1"));
 out.set("ok",Json::boolean_value(result.ok));
 if(!result.ok)out.set("error",Json::string_value(result.error));
 out.set("scenes",Json::number(result.scenes));
 out.set("actions",Json::number(result.actions));
 out.set("actors",Json::number(result.actors));
 out.set("objects",Json::number(result.objects));
 out.set("dialogue",Json::number(result.dialogue));
 out.set("frames",Json::number(result.frames));
 return out;
}
inline std::string validate_script_json(std::string_view prompt,unsigned duration_seconds){
 return write_json(script_validation_json_value(validate_script(prompt,duration_seconds)));
}
}
