#include "planner.hpp"
#include "story_document.hpp"
#include <iostream>
#include <stdexcept>
using namespace cineforge;
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
int main(){
 try{
  auto caps=planner_capabilities();
  check(caps.schema=="cineforge.capabilities.v1"&&caps.story_schema=="cineforge.story.v1","capability schema");
  check(caps.max_actors==8&&caps.max_clauses==128&&caps.min_duration_seconds==2&&caps.max_duration_seconds==300,"capability limits");
  check(std::find(caps.actions.begin(),caps.actions.end(),"move")!=caps.actions.end(),"manifest move action");
  check(std::find(caps.actions.begin(),caps.actions.end(),"strike")!=caps.actions.end(),"manifest strike action");
  check(std::find(caps.actions.begin(),caps.actions.end(),"nod")!=caps.actions.end(),"manifest nod action");
  check(std::find(caps.actions.begin(),caps.actions.end(),"exit")!=caps.actions.end(),"manifest exit action");
  check(std::find(caps.biomes.begin(),caps.biomes.end(),"desert")!=caps.biomes.end(),"manifest desert biome");
  check(std::find(caps.weather.begin(),caps.weather.end(),"rain")!=caps.weather.end(),"manifest rain weather");
  check(!caps.grammar_examples.empty(),"manifest grammar examples");
  auto manifest=parse_json(capabilities_json());
  check(manifest.at("schema").text==caps.schema&&manifest.at("max_actors").text=="8","manifest JSON");
  check(manifest.at("grammar_examples").items.size()==caps.grammar_examples.size(),"manifest grammar count");
  // Structured validation report for local or remote planner output.
  auto good=validate_script("A hero named Ada. Ada waves.",6);
  check(good.ok&&good.scenes==1&&good.actors==1&&good.actions>=2&&good.frames==180,"validation success report");
  auto goodReport=parse_json(validate_script_json("A hero named Ada. Ada waves.",6));
  check(goodReport.at("ok").boolean&&goodReport.at("frames").text=="180","validation success JSON");
  auto bad=validate_script("Alex flies.",6);
  check(!bad.ok&&!bad.error.empty(),"validation failure report");
  auto badReport=parse_json(validate_script_json("Alex flies.",6));
  check(!badReport.at("ok").boolean&&!badReport.at("error").text.empty(),"validation failure JSON");
  // Planner story JSON carries an explicit versioned schema accepted/preserved by resolver.
  auto story=plan_text("Scene in desert at night with rain. Hero waves.",6);
  auto document=parse_json(story_json(story));
  check(document.at("schema").text=="cineforge.story.v1","planner story schema");
  check(document.at("scenes").items[0].at("world").at("weather").text=="rain","planner schema world weather");
  auto resolved=parse_json(resolve_story_json(story_json(story)));
  check(resolved.at("schema").text=="cineforge.story.v1"&&resolved.at("scenes").items[0].at("world").at("weather").text=="rain","resolved schema preservation");
  try{resolve_story_json(R"({"schema":"cineforge.story.v999","scenes":[{"id":"x","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"a","start":[0,0,0]}],"actions":[]}]})");throw std::runtime_error("wrong story schema accepted");}catch(const std::invalid_argument&){}
  std::cout<<"planner tests passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<"planner tests failed: "<<e.what()<<'\n';return 1;}
}
