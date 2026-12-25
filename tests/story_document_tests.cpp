#include "story_document.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace cineforge;
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F f,const char* message="invalid story document accepted"){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error(message);}
static const Json& actor(Json& scene,const std::string& id){
 for(auto& item:scene.at("actors").items)if(item.at("id").text==id)return item;
 throw std::runtime_error("actor missing in test output");
}
static const Json& object(Json& scene,const std::string& id){
 for(auto& item:scene.at("objects").items)if(item.at("id").text==id)return item;
 throw std::runtime_error("object missing in test output");
}
int main(){
 try{
  constexpr double pi=3.141592653589793;
  auto close=[](double a,double b){return std::abs(a-b)<1e-6;};
  // Strict JSON parsing and serialization.
  auto round=parse_json("{\"text\":\"line\\nquote\\\"slash\\\\unicode \\u263a \\ud83d\\ude00\",\"n\":-1.25e2,\"ok\":true,\"a\":[null,0]}");
  check(round.at("text").text=="line\nquote\"slash\\unicode \xE2\x98\xBA \xF0\x9F\x98\x80","JSON string escapes");
  check(round.at("n").text=="-1.25e2","JSON number token preserved");
  auto reparsed=parse_json(write_json(round));
  check(write_json(reparsed)==write_json(round),"JSON round trip");
  rejects([]{parse_json("{\"a\":1,\"a\":2}");},"duplicate JSON key accepted");
  rejects([]{parse_json("{\"a\":1,}");},"trailing comma accepted");
  rejects([]{parse_json("01");},"leading zero accepted");
  rejects([]{parse_json("\"bad\\x\"");},"invalid escape accepted");
  rejects([]{parse_json("{\"a\":1} trailing");},"trailing JSON accepted");
  rejects([]{parse_json("{\"a\":\"\x01\"}");},"raw control character accepted");

  // Actor/yaw/equipment continuity across same-location scenes, location cuts and revisits.
  const char* continuitySource=R"({
    "appearances":{"hero":{"role":"hero","shirt":[0.2,0.4,0.8]}},
    "scenes":[
      {"id":"s1","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"hero","start":[0,0,0],"sword":true}],
       "actions":[{"kind":"move","actor":"hero","begin":0,"end":30,"destination":[2,0,0]}]},
      {"id":"s2","location":"house","version":1,"fps":30,"ticks":30,"actors":[{"id":"hero","start":[0,0,0]}],
       "actions":[{"kind":"wave","actor":"hero","begin":0,"end":30,"destination":[0,0,0]}]},
      {"id":"s3","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"hero"}],
       "actions":[{"kind":"wave","actor":"hero","begin":0,"end":30,"destination":[0,0,0]}]}
    ]
  })";
  auto rawContinuity=parse_json(continuitySource);
  auto resolvedText=resolve_story_json(continuitySource);
  check(resolvedText==resolve_story_json(continuitySource),"resolver determinism");
  auto doc=parse_json(resolvedText);
  check(doc.at("scenes").items.size()==3,"resolved scene count");
  for(auto& scene:doc.at("scenes").items)check(scene.at("appearances").at("hero").at("role").text=="hero","appearances propagated");
  auto& parkRevisit=doc.at("scenes").items[2];
  auto& hero=actor(parkRevisit,"hero");
  check(close(json_number(hero.at("start").items[0],"x"),2),"revisit start position");
  check(json_bool(hero.at("sword"),"sword"),"equipment continuity");
  bool foundFace=false;
  for(auto& action:parkRevisit.at("actions").items){
   if(action.at("kind").text=="face"&&action.at("actor").text=="hero"&&json_integer(action.at("begin"),"begin",0,100000)==0){
    foundFace=true;
    check(close(json_number(action.at("destination").items[0],"yaw"),pi/2),"revisit facing action");
   }
  }
  check(foundFace,"missing continuity facing action");
  // Invalid input must not be silently accepted or partially resolved.
  rejects([&]{resolve_story_json("{\"scenes\":[]}");},"empty story accepted");
  rejects([&]{resolve_story_json("{\"unknown\":1,\"scenes\":[]}");},"unknown root field accepted");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"x","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"a","start":[0,0,0]}],"actions":[]},{"id":"x","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"a","start":[0,0,0]}],"actions":[]}]})");},"duplicate scene id accepted");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"x","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"a","start":[0,0,0]}],"actions":[]},{"id":"y","location":"park","version":1,"fps":24,"ticks":30,"actors":[{"id":"a","start":[0,0,0]}],"actions":[]}]})");},"mixed fps accepted");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"x","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"a","start":[0,0,0]}],"actions":[{"kind":"unknown","actor":"a","begin":0,"end":10,"destination":[0,0,0]}]}]})");},"unknown action accepted");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"x","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"a"}],"actions":[]}]})");},"missing actor start accepted");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"x","location":"park","version":1,"fps":30,"ticks":30,"world":{"biome":"forest"},"actors":[{"id":"a","start":[0,0,0]}],"actions":[]},{"id":"y","location":"park","version":1,"fps":30,"ticks":30,"world":{"biome":"village"},"actors":[{"id":"a","start":[0,0,0]}],"actions":[]}]})");},"changing location biome accepted");

  // Object ownership events and carried objects persist across scenes and locations.
  const char* objectSource=R"({
    "scenes":[
      {"id":"o1","location":"park","version":1,"fps":30,"ticks":30,
       "actors":[{"id":"hero","start":[0,0,0]},{"id":"friend","start":[0.8,0,0]}],
       "objects":[{"id":"box","position":[0.15,0,0]}],
       "object_events":[{"tick":0,"kind":"pickup","object":"box","actor":"hero"},{"tick":10,"kind":"exchange","object":"box","actor":"hero","recipient":"friend"}],
       "actions":[]},
      {"id":"o2","location":"house","version":1,"fps":30,"ticks":30,
       "actors":[{"id":"hero","start":[0,0,0]},{"id":"friend","start":[0.8,0,0]}],
       "objects":[{"id":"box","owner":"friend"}],
       "actions":[]}
    ]
  })";
  auto carried=resolve_story_document(parse_json(objectSource));
  auto& initialCarriedBox=object(carried.at("scenes").items[0],"box");
  check(!initialCarriedBox.has("owner")&&close(json_number(initialCarriedBox.at("position").items[0],"x"),0.15),"scene initial object state overwritten by end state");
  auto& carriedBox=object(carried.at("scenes").items[1],"box");
  check(carriedBox.at("owner").text=="friend","carried ownership not inherited");
  check(carriedBox.has("position"),"carried object missing resolved position");
  // Scene output keeps the resolved initial actor flags; end state is used only for the next scene.
  auto drawn=resolve_story_document(parse_json(R"({"scenes":[
    {"id":"a","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"hero","start":[0,0,0]}],
     "actions":[{"kind":"draw_sword","actor":"hero","begin":0,"end":12,"destination":[0,0,0]},{"kind":"move","actor":"hero","begin":12,"end":30,"destination":[1,0,0]}]},
    {"id":"b","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"hero"}],"actions":[]}
  ]})"));
  check(!actor(drawn.at("scenes").items[0],"hero").has("sword"),"initial sword flag overwritten by end state");
  check(json_bool(actor(drawn.at("scenes").items[1],"hero").at("sword"),"sword"),"end sword flag not carried to next scene");
  // Unowned object dropped in a revisited location restores its dropped position.
  const char* dropSource=R"({
    "scenes":[
      {"id":"d1","location":"park","version":1,"fps":30,"ticks":30,
       "actors":[{"id":"hero","start":[0,0,0]}],
       "objects":[{"id":"box","position":[0,0,0]}],
       "object_events":[{"tick":0,"kind":"pickup","object":"box","actor":"hero"},{"tick":30,"kind":"drop","object":"box","actor":"hero"}],
       "actions":[{"kind":"move","actor":"hero","begin":0,"end":30,"destination":[2,0,0]}]},
      {"id":"d2","location":"house","version":1,"fps":30,"ticks":30,"actors":[{"id":"friend","start":[0,0,0]}],"actions":[]},
      {"id":"d3","location":"park","version":1,"fps":30,"ticks":30,
       "actors":[{"id":"hero"}],"objects":[{"id":"box"}],"actions":[]}
    ]
  })";
  auto dropResolved=resolve_story_document(parse_json(dropSource));
  auto& md=dropResolved.at("scenes").items;
  check(!object(md[0],"box").has("owner")&&close(json_number(object(md[0],"box").at("position").items[0],"x"),0),"dropped object initial state overwritten");
  check(close(json_number(object(md[2],"box").at("position").items[0],"x"),2),"dropped object revisit position");
  check(!object(md[2],"box").has("owner"),"dropped object still owned");
  check(close(json_number(actor(md[2],"hero").at("start").items[0],"x"),2),"hero revisit position");
  // Invalid ownership and cross-location teleports reject.
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"x","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"a","start":[0,0,0]},{"id":"b","start":[0.8,0,0]}],"objects":[{"id":"box","position":[0,0,0]}],"object_events":[{"tick":0,"kind":"pickup","object":"box","actor":"a"}],"actions":[]},{"id":"y","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"a","start":[0,0,0]},{"id":"b","start":[0.8,0,0]}],"objects":[{"id":"box","position":[0,0,0],"owner":"b"}],"actions":[]}]})");},"implicit ownership transfer accepted");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"x","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"a","start":[0,0,0]}],"objects":[{"id":"box","position":[0,0,0]}],"actions":[]},{"id":"y","location":"house","version":1,"fps":30,"ticks":30,"actors":[{"id":"a","start":[0,0,0]}],"objects":[{"id":"box","position":[0,0,0]}],"actions":[]}]})");},"unowned object teleported accepted");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"x","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"a","start":[0,0,0]}],"objects":[{"id":"box","position":[0,0,0],"owner":"b"}],"actions":[]}]})");},"explicit owner absent from scene accepted");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"x","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"a","start":[0,0,0]}],"objects":[{"id":"box","owner":"a"}],"actions":[]}]})");},"owner object without state or position accepted");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"x","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"a","start":[0,0,0]}],"objects":[{"id":"box","position":[0,0,0]}],"object_events":[{"tick":0,"kind":"pickup","object":"box","actor":"a"}],"actions":[]},{"id":"y","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"a","start":[0,0,0]}],"objects":[{"id":"box"}],"object_events":[{"tick":0,"kind":"drop","object":"box","actor":"a"}],"actions":[]},{"id":"z","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"a","start":[0,0,0]},{"id":"b","start":[0.8,0,0]}],"objects":[{"id":"box"}],"object_events":[{"tick":0,"kind":"exchange","object":"box","actor":"a","recipient":"b"}],"actions":[]}]})");},"exchange of unowned object accepted");

  // Cross-scene visibility requires an explicit enter after an exit (or omission).
  const char* hiddenSource=R"({"scenes":[
    {"id":"p1","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"hero","start":[0,0,0]}],
     "actions":[{"kind":"exit","actor":"hero","begin":0,"end":10,"destination":[0,0,0],"target":"right"}]},
    {"id":"p2","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"hero"}],"actions":[]}
  ]})";
  rejects([&]{resolve_story_json(hiddenSource);},"hidden actor re-entry without enter accepted");
  const char* reentrySource=R"({"scenes":[
    {"id":"p1","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"hero","start":[0,0,0]}],
     "actions":[{"kind":"exit","actor":"hero","begin":0,"end":10,"destination":[0,0,0],"target":"right"}]},
    {"id":"p2","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"hero"}],
     "actions":[{"kind":"enter","actor":"hero","begin":0,"end":10,"destination":[0,0,0],"target":"right"}]}
  ]})";
  auto reentry=resolve_story_document(parse_json(reentrySource));
  check(reentry.at("scenes").items.size()==2,"presence story resolution");
  rejects([&]{resolve_story_json(R"({"scenes":[
    {"id":"p1","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"hero","start":[0,0,0]}],"actions":[]},
    {"id":"p2","location":"park","version":1,"fps":30,"ticks":30,"actors":[{"id":"hero"}],
     "actions":[{"kind":"enter","actor":"hero","begin":0,"end":10,"destination":[0,0,0],"target":"right"}]}
  ]})");},"double enter while already present accepted");

  // Weather and fades are validated and preserved through the resolver.
  const char* weatherFadeSource=R"({"scenes":[
    {"id":"w1","location":"rainwood","version":1,"fps":30,"ticks":20,"world":{"biome":"forest","seed":9,"time":"night","fog":false,"weather":"rain"},
     "actors":[{"id":"hero","start":[0,0,0]}],"actions":[],
     "fades":[{"begin":0,"end":5,"from":1,"to":0,"color":[0,0,0]},{"begin":15,"end":21,"from":0,"to":1}]}
  ]})";
  auto weatherFade=resolve_story_document(parse_json(weatherFadeSource));
  check(weatherFade.at("scenes").items[0].at("world").at("weather").text=="rain"&&weatherFade.at("scenes").items[0].at("fades").items.size()==2,"resolver weather/fades");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"w","location":"rainwood","version":1,"fps":30,"ticks":20,"world":{"biome":"forest","weather":"hail"},"actors":[{"id":"hero","start":[0,0,0]}],"actions":[]}]})");},"unknown weather accepted");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"w","location":"rainwood","version":1,"fps":30,"ticks":20,"actors":[{"id":"hero","start":[0,0,0]}],"actions":[],"fades":[{"begin":0,"end":10,"from":1,"to":0},{"begin":5,"end":15,"from":0,"to":1}]}]})");},"overlapping fades accepted");

  // Scene music and SFX references are validated and preserved.
  const char* audioSource=R"({"scenes":[
    {"id":"a1","location":"square","version":1,"fps":30,"ticks":30,
     "actors":[{"id":"hero","start":[0,0,0]}],"actions":[],
     "music":"res://audio/generated/loop.wav",
     "sfx":[{"tick":10,"audio":"res://audio/generated/chime.wav"}]}
  ]})";
  auto audioScene=resolve_story_document(parse_json(audioSource));
  check(audioScene.at("scenes").items[0].at("music").text=="res://audio/generated/loop.wav"&&audioScene.at("scenes").items[0].at("sfx").items.size()==1,"resolver music/sfx");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"a","location":"square","version":1,"fps":30,"ticks":30,"actors":[{"id":"hero","start":[0,0,0]}],"actions":[],"music":"res://audio/../secret.wav"}]})");},"unsafe music path accepted");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"a","location":"square","version":1,"fps":30,"ticks":30,"actors":[{"id":"hero","start":[0,0,0]}],"actions":[],"sfx":[{"tick":99,"audio":"res://audio/generated/chime.wav"}]}]})");},"out-of-range sfx tick accepted");

  // Visual style selection is validated and preserved.
  for(const char* styleName:{"voxel","lowpoly","cartoon","anime"}){
   const std::string styleSource=std::string(R"({"scenes":[{"id":"s1","location":"park","version":1,"fps":30,"ticks":30,"visual_style":")")+styleName+R"(","actors":[{"id":"hero","start":[0,0,0]}],"actions":[]}]})";
   auto styleScene=resolve_story_document(parse_json(styleSource));
   check(styleScene.at("scenes").items[0].at("visual_style").text==styleName,"resolver visual style");
  }
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"s","location":"park","version":1,"fps":30,"ticks":30,"visual_style":"unknown","actors":[{"id":"hero","start":[0,0,0]}],"actions":[]}]})");},"unknown visual style accepted");
  // Creature set-piece behavior directives are validated and preserved.
  auto creatureScene=resolve_story_json(R"({"scenes":[{"id":"c","location":"park","version":1,"fps":30,"ticks":30,"set_assets":[{"kind":"dragon","position":[0,0,-3],"color":[0.3,0.5,0.3],"scale":0.7,"behavior":"guard"},{"kind":"castle","position":[0,0,-7],"scale":0.8,"behavior":"idle"}],"actors":[{"id":"hero","start":[0,0,0]}],"actions":[]}]})");
  check(parse_json(creatureScene).at("scenes").items[0].at("set_assets").items[0].at("behavior").text=="guard","set asset behavior preserved");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"c","location":"park","version":1,"fps":30,"ticks":30,"set_assets":[{"kind":"dragon","behavior":"berserk"}],"actors":[{"id":"hero","start":[0,0,0]}],"actions":[]}]})");},"unknown set asset behavior accepted");
  // Authored dragon set-piece actions validate ids, targets, kinds and overlap.
  auto creatureActions=resolve_story_json(R"({"scenes":[{"id":"c","location":"park","version":1,"fps":30,"ticks":60,"set_assets":[{"kind":"dragon","id":"ember","position":[-2,2,0],"behavior":"guard"}],"creature_actions":[{"asset":"ember","kind":"move","begin":0,"end":20,"destination":[-1,2,0]},{"asset":"ember","kind":"breath","begin":25,"end":40}],"actors":[{"id":"hero","start":[0,0,0]}],"actions":[]}]})");
  check(parse_json(creatureActions).at("scenes").items[0].at("creature_actions").items.size()==2,"creature actions preserved");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"c","location":"park","version":1,"fps":30,"ticks":60,"set_assets":[{"kind":"dragon","id":"ember","position":[0,2,0]}],"creature_actions":[{"asset":"missing","kind":"roar","begin":0,"end":10}],"actors":[{"id":"hero","start":[0,0,0]}],"actions":[]}]})");},"unknown creature action asset accepted");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"c","location":"park","version":1,"fps":30,"ticks":60,"set_assets":[{"kind":"dragon","id":"ember","position":[0,2,0]}],"creature_actions":[{"asset":"ember","kind":"dance","begin":0,"end":10}],"actors":[{"id":"hero","start":[0,0,0]}],"actions":[]}]})");},"unknown creature action kind accepted");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"c","location":"park","version":1,"fps":30,"ticks":60,"set_assets":[{"kind":"dragon","id":"ember","position":[0,2,0]}],"creature_actions":[{"asset":"ember","kind":"breath","begin":0,"end":20},{"asset":"ember","kind":"roar","begin":10,"end":30}],"actors":[{"id":"hero","start":[0,0,0]}],"actions":[]}]})");},"overlapping creature actions accepted");
  auto targeted=resolve_story_json(R"({"scenes":[{"id":"c","location":"park","version":1,"fps":30,"ticks":60,"set_assets":[{"kind":"dragon","id":"ember","position":[0,2,0]}],"creature_actions":[{"asset":"ember","kind":"face","begin":0,"end":20,"target":"hero"},{"asset":"ember","kind":"breath","begin":25,"end":40,"target":"hero"}],"actors":[{"id":"hero","start":[0,0,0]}],"actions":[]}]})");
  check(parse_json(targeted).at("scenes").items[0].at("creature_actions").items[0].at("target").text=="hero","creature action target preserved");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"c","location":"park","version":1,"fps":30,"ticks":60,"set_assets":[{"kind":"dragon","id":"ember","position":[0,2,0]}],"creature_actions":[{"asset":"ember","kind":"breath","begin":0,"end":20,"target":"missing"}],"actors":[{"id":"hero","start":[0,0,0]}],"actions":[]}]})");},"unknown creature action target accepted");

  // Navigation is validated through the same obstacle-aware route used by the renderer.
  const char* navSource=R"({
    "scenes":[
      {"id":"n1","location":"village-test","version":1,"fps":30,"ticks":120,"navigation":true,
       "world":{"biome":"village","seed":123,"time":"day","fog":false},
       "actors":[{"id":"hero","start":[-3,0,0]}],
       "set_assets":[{"kind":"chair","position":[0,0,-0.3],"scale":1.0,"color":[0.5,0.5,0.5]}],
       "actions":[{"kind":"move","actor":"hero","begin":0,"end":120,"destination":[3,0,0]}]}
    ]
  })";
  auto nav=resolve_story_document(parse_json(navSource));
  check(nav.at("scenes").items.size()==1,"navigation scene resolution");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"n","location":"village-test","version":1,"fps":30,"ticks":30,"navigation":true,"world":{"biome":"village","seed":123},"actors":[{"id":"hero","start":[0,0,0]}],"set_assets":[{"kind":"chair","position":[0,0,0]}],"actions":[]}]})");},"blocked navigation start accepted");
  rejects([&]{resolve_story_json(R"({"scenes":[{"id":"n","location":"village-test","version":1,"fps":30,"ticks":30,"navigation":true,"layout":{"requests":[{"kind":"unknown","scale":1,"color":[1,1,1]}]},"actors":[{"id":"hero","start":[0,0,0]}],"actions":[]}]})");},"invalid layout request accepted");
  std::cout<<"story document tests passed\n";
  return 0;
 }catch(const std::exception& e){std::cerr<<"story document tests failed: "<<e.what()<<'\n';return 1;}
}
