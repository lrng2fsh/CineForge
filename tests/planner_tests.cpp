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
  check(std::find(caps.visual_styles.begin(),caps.visual_styles.end(),"voxel")!=caps.visual_styles.end(),"manifest voxel style");
  check(std::find(caps.visual_styles.begin(),caps.visual_styles.end(),"lowpoly")!=caps.visual_styles.end(),"manifest lowpoly style");
  check(std::find(caps.visual_styles.begin(),caps.visual_styles.end(),"cartoon")!=caps.visual_styles.end(),"manifest cartoon style");
  check(std::find(caps.visual_styles.begin(),caps.visual_styles.end(),"anime")!=caps.visual_styles.end(),"manifest anime style");
  check(std::find(caps.planners.begin(),caps.planners.end(),"chat-completions")!=caps.planners.end(),"manifest chat planner");
  check(std::find(caps.planners.begin(),caps.planners.end(),"action-file")!=caps.planners.end(),"manifest action-file planner");
  check(caps.normalizer=="cineforge.script-normalizer.v1","manifest normalizer version");
  check(!caps.grammar_examples.empty(),"manifest grammar examples");
  auto manifest=parse_json(capabilities_json());
  check(manifest.at("schema").text==caps.schema&&manifest.at("max_actors").text=="8","manifest JSON");
  check(manifest.at("grammar_examples").items.size()==caps.grammar_examples.size(),"manifest grammar count");
  check(manifest.at("creatures").items.size()==1&&manifest.at("creatures").items[0].at("kind").text=="dragon"&&manifest.at("creatures").items[0].at("animated").boolean,"manifest creature registry");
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
  // Script normalization strips common planner formatting and decomposes compound clauses.
  auto cleaned=normalize_action_script("```text\n- Ada waves.\n1. Then Ben nods.\n```\n**Ada waits.**\n");
  check(cleaned.find("- ") == std::string::npos && cleaned.find("```") == std::string::npos, "markdown normalization");
  auto compound=plan_text("Scene in desert named dunes at dusk.\n- A hero named Ada and a villager named Ben.\n1. Ada waves and Ben nods.\n2. Then Ada shakes her head, then Ben walks to the right.",10);
  check(compound.scenes.size()==1&&compound.scenes[0].movie.actors.size()==2,"compound declarations");
  auto hasKind=[&](const TextScene& scene,const std::string& kind){
   return std::any_of(scene.actions.begin(),scene.actions.end(),[&](const ActionIR& a){return a.kind==kind;});
  };
  check(hasKind(compound.scenes[0],"wave")&&hasKind(compound.scenes[0],"nod")&&hasKind(compound.scenes[0],"shake")&&hasKind(compound.scenes[0],"move"),"compound beat decomposition");
  auto objectAlias=plan_text("An object named parcel near Ada. Ada takes the parcel. Ada drops the parcel.",8);
  check(objectAlias.scenes[0].object_events.size()==2&&objectAlias.scenes[0].object_events[0].kind=="pickup"&&objectAlias.scenes[0].object_events[1].kind=="drop","takes/drops aliases");
  auto longForm=plan_text("Scene in village named haven at dusk. A hero named Ada. A villager named Ben. An object named parcel near Ada. Ada takes parcel. Ada meets Ben. Ada gives parcel to Ben. Ada waves and Ben nods. Ben shakes her head. Scene in desert named dunes at night with rain. Ada waves. Ben nods. Scene in forest at dawn. Ada walks left and Ben runs right. Ada looks happy and Ben looks worried.",30);
  check(longForm.scenes.size()==3,"long-form scene decomposition");
  unsigned longFrames=0;
  for(auto& scene:longForm.scenes){validate(scene.movie);longFrames+=scene.movie.ticks+1;}
  check(longFrames==900,"long-form exact frame budget");
  check(story_json(longForm).find("\"weather\":\"rain\"")!=std::string::npos,"long-form weather schema");
  // Director-text dragon declarations become set assets with authored creature actions.
  auto dragon=plan_text("Scene in mountain named citadel at day. A guardian named Brann. A dragon named Ember. Brann waves. Ember flies left. Ember faces Brann. Ember breathes fire at Brann. Ember roars.",12);
  auto dragonDoc=parse_json(story_json(dragon));
  auto dragonScene=dragonDoc.at("scenes").items[0];
  check(dragonScene.at("set_assets").items.size()==1&&dragonScene.at("set_assets").items[0].at("id").text=="ember","planner dragon asset");
  check(dragonScene.at("creature_actions").items.size()==4&&dragonScene.at("creature_actions").items[0].at("kind").text=="move"&&dragonScene.at("creature_actions").items[2].at("kind").text=="breath"&&dragonScene.at("creature_actions").items[2].at("target").text=="brann","planner dragon actions");
  (void)parse_json(resolve_story_json(story_json(dragon)));
  // A directed dragon attack knocks down a targeted actor, who can later recover.
  auto dragonAttack=plan_text("Scene in mountain named citadel at day. A guardian named Brann. A dragon named Ember. Brann waves. Ember attacks Brann. Ember attacks Brann. Brann recovers.",12);
  auto attackDoc=parse_json(story_json(dragonAttack));
  auto attackScene=attackDoc.at("scenes").items[0];
  bool hasFall=false,hasRecover=false,hasWorried=false;
  for(auto& action:attackScene.at("actions").items){
   if(action.at("kind").text=="fall")hasFall=true;
   if(action.at("kind").text=="recover")hasRecover=true;
   if(action.at("kind").text=="expression"&&action.at("target").text=="worried")hasWorried=true;
  }
  if(!hasFall||!hasRecover||!hasWorried||attackScene.at("creature_actions").items[0].at("target").text!="brann")throw std::runtime_error("dragon attack health/knockdown");
  (void)parse_json(resolve_story_json(story_json(dragonAttack)));
  // Dragon positions persist when revisiting the same location.
  auto dragonRevisit=plan_text("Scene in mountain named citadel at day. A guardian named Brann. A dragon named Ember. Brann waves. Ember flies left. Scene in village named haven at dusk. Brann waves. Scene in mountain named citadel at day. Brann waves. Ember roars.",12);
  auto revisitDoc=parse_json(story_json(dragonRevisit));
  auto firstAsset=revisitDoc.at("scenes").items[0].at("set_assets").items[0];
  auto revisitAsset=revisitDoc.at("scenes").items[2].at("set_assets").items[0];
  if(firstAsset.at("position").items[0].text!="-3.8"||revisitAsset.at("position").items[0].text!="-6.3")throw std::runtime_error("dragon revisit position persistence");
  std::cout<<"planner tests passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<"planner tests failed: "<<e.what()<<'\n';return 1;}
}
