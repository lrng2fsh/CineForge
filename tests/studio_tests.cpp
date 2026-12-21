#include "planner.hpp"
#include "studio.hpp"
#include <iostream>
#include <stdexcept>
using namespace cineforge;
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F f,const char* message="invalid studio input accepted"){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error(message);}
int main(){
 try{
  auto story=story_json(plan_text("Scene in village named haven at dusk. A guardian named Brann. A messenger named Tessa. An object named parcel near Brann. Brann takes parcel. Brann meets Tessa. Brann gives parcel to Tessa. Tessa waves. Brann says \"Ready.\"",12));
  auto info=parse_json(story_info_json(story));
  check(info.at("schema").text=="cineforge.story-info.v1","info schema");
  check(info.at("story_schema").text=="cineforge.story.v1","info story schema");
  check(info.at("scenes").text=="1"&&info.at("fps").text=="30","info scene/fps");
  check(info.at("total_frames").text=="360"&&info.at("duration_seconds").text=="12","info frame budget");
  check(info.at("actors").items.size()==2,"info actors");
  check(info.find("brann")==nullptr,"info unexpected root field");
  check(info.at("visual_styles").items.size()==1&&info.at("visual_styles").items[0].text=="voxel","info default style");
  check(info.at("actions").items.empty()&&info.at("actions").text!="0","info action count nonzero");
  check(info.at("dialogue").text=="1"&&info.at("objects").text=="1","info dialogue/object counts");
  auto sceneEntry=info.at("scene_list").items[0];
  check(sceneEntry.at("id").text=="scene-1"&&sceneEntry.at("location").text=="haven"&&sceneEntry.at("biome").text=="village","info scene identity");
  check(sceneEntry.at("time").text=="dusk"&&sceneEntry.at("visual_style").text=="voxel"&&sceneEntry.at("dialogue_mode").text=="bubbles","info scene defaults");
  check(sceneEntry.at("actors").items.size()==2,"info scene cast");
  // Edits validate, persist, and preserve the editable story structure.
  StoryEdit edit; edit.style="cartoon"; edit.dialogue_mode="bubbles"; edit.time="night"; edit.weather="rain";
  auto editedText=edit_story_json(story,edit);
  auto edited=parse_json(editedText);
  auto editedScene=edited.at("scenes").items[0];
  check(editedScene.at("visual_style").text=="cartoon"&&editedScene.at("dialogue_mode").text=="bubbles","edit style/dialogue");
  check(editedScene.at("world").at("time").text=="night"&&editedScene.at("world").at("weather").text=="rain","edit world");
  check(edited.at("scenes").items.size()==1&&edited.at("schema").text=="cineforge.story.v1","edit preserves structure");
  auto editedInfo=parse_json(story_info_json(editedText));
  check(editedInfo.at("visual_styles").items[0].text=="cartoon"&&editedInfo.at("scene_list").items[0].at("dialogue_mode").text=="bubbles","edited info reflects changes");
  // Scene-scoped edits require an existing scene and only affect that scene.
  StoryEdit scoped; scoped.scene="scene-1"; scoped.style="lowpoly";
  auto scopedOut=parse_json(edit_story_json(story,scoped));
  check(scopedOut.at("scenes").items[0].at("visual_style").text=="lowpoly","scoped edit style");
  StoryEdit missing; missing.scene="missing"; missing.style="voxel";
  rejects([&]{edit_story_json(story,missing);},"unknown scene accepted");
  StoryEdit empty; rejects([&]{edit_story_json(story,empty);},"empty edit accepted");
  StoryEdit badStyle; badStyle.style="unknown"; rejects([&]{edit_story_json(story,badStyle);},"unknown style accepted");
  StoryEdit badMode; badMode.dialogue_mode="speech"; rejects([&]{edit_story_json(story,badMode);},"unknown dialogue mode accepted");
  StoryEdit badTime; badTime.time="midnight"; rejects([&]{edit_story_json(story,badTime);},"unknown time accepted");
  StoryEdit badWeather; badWeather.weather="hail"; rejects([&]{edit_story_json(story,badWeather);},"unknown weather accepted");
  rejects([&]{story_info_json(R"({"scenes":[]})");},"invalid story info accepted");
  std::cout<<"studio tests passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<"studio tests failed: "<<e.what()<<'\n';return 1;}
}
