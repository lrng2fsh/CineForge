#pragma once
#include "capabilities.hpp"
#include "creatures.hpp"
#include "json.hpp"
#include "layout.hpp"
#include "stage.hpp"
#include "story.hpp"
#include <algorithm>
#include <map>
#include <set>

namespace cineforge {
namespace story_document_detail {
inline bool valid_story_name(std::string_view value){
 if(value.empty()||value.size()>64)return false;
 for(unsigned char c:value)if(c<0x21||c>0x7e)return false;
 return true;
}
inline Vec3 read_vec3(const Json& value,const std::string& label){
 if(value.kind!=Json::Kind::Array||value.items.size()!=3)throw std::invalid_argument(label+" must be a three-number array");
 return {
  json_number(value.items[0],label),
  json_number(value.items[1],label),
  json_number(value.items[2],label)
 };
}
inline Json write_vec3(Vec3 value){
 Json out=Json::array();
 out.items={Json::number(value.x),Json::number(value.y),Json::number(value.z)};
 return out;
}
inline void set_optional_bool(Json& object,std::string_view key,bool value){
 if(value)object.set(std::string(key),Json::boolean_value(true));
 else object.erase(key);
}
inline WorldRecipe read_world(const Json& scene){
 WorldRecipe world;
 if(scene.has("world")){
  const Json& recipe=scene.at("world");
  json_check_keys(recipe,{"biome","seed","time","fog","weather"},"world");
  if(recipe.has("biome"))world.biome=json_string(recipe.at("biome"),"world biome");
  if(recipe.has("time"))world.time=json_string(recipe.at("time"),"world time");
  if(recipe.has("seed"))world.seed=static_cast<std::uint32_t>(json_integer(recipe.at("seed"),"world seed",0,4294967295LL));
  if(recipe.has("fog"))world.fog=json_bool(recipe.at("fog"),"world fog");
  if(recipe.has("weather"))world.weather=json_string(recipe.at("weather"),"world weather");
  validate_world(world);
 }
 return world;
}
inline std::map<std::string,std::string> read_roles(const Json* rootAppearances,const Json& scene){
 std::map<std::string,std::string> roles;
 const Json* source=rootAppearances;
 if(!source&&scene.has("appearances"))source=&scene.at("appearances");
 if(!source)return roles;
 if(source->kind!=Json::Kind::Object)throw std::invalid_argument("appearances must be an object");
 for(const auto& [id,recipe]:source->fields){
  if(!valid_story_name(id))throw std::invalid_argument("invalid appearance id");
  if(recipe.kind!=Json::Kind::Object)throw std::invalid_argument("appearance must be an object");
  std::string role="hero";
  if(recipe.has("role")){
   role=json_string(recipe.at("role"),"appearance role");
   if(!valid_identifier(role))throw std::invalid_argument("invalid appearance role");
  }
  roles[id]=role;
 }
 return roles;
}
inline void read_actor_entries(const Json& scene,const std::map<std::string,std::string>& roles,MovieIR& movie,std::vector<bool>& hasStart){
 const Json& actors=scene.at("actors");
 if(actors.kind!=Json::Kind::Array||actors.items.size()>64)throw std::invalid_argument("actors must be an array of at most 64 entries");
 hasStart.assign(actors.items.size(),false);
 for(const Json& entry:actors.items){
  json_check_keys(entry,{"id","start","sword","zombie","downed"},"actor");
  std::string id=json_string(entry.at("id"),"actor id");
  if(!valid_story_name(id))throw std::invalid_argument("invalid actor id");
  Vec3 start{0,0,0};
  if(entry.has("start")){
   start=read_vec3(entry.at("start"),"actor start");
   hasStart[movie.actors.size()]=true;
  }
  bool sword=entry.has("sword")?json_bool(entry.at("sword"),"actor sword"):false;
  bool zombie=entry.has("zombie")?json_bool(entry.at("zombie"),"actor zombie"):false;
  bool downed=entry.has("downed")?json_bool(entry.at("downed"),"actor downed"):false;
  auto role=roles.find(id);
  movie.actors.push_back({id,start,sword,zombie,downed,role==roles.end()?std::string("hero"):role->second});
 }
 if(movie.actors.empty())throw std::invalid_argument("scene has no actors");
}
inline void read_actions(const Json& scene,const CapabilityRegistry& registry,MovieIR& movie){
 const Json& actions=scene.at("actions");
 if(actions.kind!=Json::Kind::Array||actions.items.size()>10000)throw std::invalid_argument("actions must be an array of at most 10000 entries");
 for(const Json& entry:actions.items){
  json_check_keys(entry,{"kind","actor","begin","end","destination","target"},"action");
  ActionIR action;
  action.kind=json_string(entry.at("kind"),"action kind");
  action.actor=json_string(entry.at("actor"),"action actor");
  action.begin=static_cast<unsigned>(json_integer(entry.at("begin"),"action begin",0,100000));
  action.end=static_cast<unsigned>(json_integer(entry.at("end"),"action end",0,100000));
  action.destination=read_vec3(entry.at("destination"),"action destination");
  if(entry.has("target"))action.target=json_string(entry.at("target"),"action target");
  registry.expand(action,movie);
 }
}
inline void append_face_action(Json& scene,const std::string& actor,unsigned begin,unsigned end,double yaw){
 Json& actions=scene.at("actions");
 if(actions.items.size()>=10000)throw std::invalid_argument("action limit exceeded after continuity");
 Json action=Json::object();
 action.set("kind",Json::string_value("face"));
 action.set("actor",Json::string_value(actor));
 action.set("begin",Json::number(static_cast<double>(begin)));
 action.set("end",Json::number(static_cast<double>(end)));
 action.set("destination",write_vec3({yaw,0,0}));
 actions.items.push_back(std::move(action));
}
inline void read_objects(const Json& scene,const std::string& location,StoryContinuity& continuity,std::vector<ObjectIR>& objects){
 if(!scene.has("objects"))return;
 const Json& list=scene.at("objects");
 if(list.kind!=Json::Kind::Array||list.items.size()>128)throw std::invalid_argument("objects must be an array of at most 128 entries");
 for(const Json& entry:list.items){
  json_check_keys(entry,{"id","position","owner"},"object");
  std::string id=json_string(entry.at("id"),"object id");
  if(!valid_story_name(id))throw std::invalid_argument("invalid object id");
  bool hasPosition=entry.has("position");
  Vec3 position=hasPosition?read_vec3(entry.at("position"),"object position"):Vec3{0,0,0};
  std::string owner=entry.has("owner")?json_string(entry.at("owner"),"object owner"):std::string{};
  if(!owner.empty()&&!valid_story_name(owner))throw std::invalid_argument("invalid object owner");
  if(!hasPosition){
   auto it=continuity.objects.find(id);
   bool resolved=it!=continuity.objects.end()&&it->second.seen&&
    (!it->second.owner.empty()||it->second.spots.count(location));
   if(!resolved)throw std::invalid_argument("object position required: "+id);
  }
  objects.push_back({id,position,owner});
 }
}
inline void read_object_events(const Json& scene,std::vector<ObjectEvent>& events){
 if(!scene.has("object_events"))return;
 const Json& list=scene.at("object_events");
 if(list.kind!=Json::Kind::Array||list.items.size()>10000)throw std::invalid_argument("object_events must be an array of at most 10000 entries");
 for(const Json& entry:list.items){
  json_check_keys(entry,{"tick","kind","object","actor","recipient"},"object event");
  ObjectEvent event;
  event.tick=static_cast<unsigned>(json_integer(entry.at("tick"),"object event tick",0,100000));
  event.kind=json_string(entry.at("kind"),"object event kind");
  event.object=json_string(entry.at("object"),"object event object");
  event.actor=json_string(entry.at("actor"),"object event actor");
  if(entry.has("recipient"))event.recipient=json_string(entry.at("recipient"),"object event recipient");
  events.push_back(std::move(event));
 }
}
inline void read_fades(const Json& scene,MovieIR& movie){
 if(!scene.has("fades"))return;
 const Json& list=scene.at("fades");
 if(list.kind!=Json::Kind::Array||list.items.size()>64)throw std::invalid_argument("fades must be an array of at most 64 entries");
 for(const Json& entry:list.items){
  json_check_keys(entry,{"begin","end","from","to","color"},"fade");
  FadeIR fade;
  fade.begin=static_cast<unsigned>(json_integer(entry.at("begin"),"fade begin",0,100000));
  fade.end=static_cast<unsigned>(json_integer(entry.at("end"),"fade end",0,100000));
  fade.from=json_number(entry.at("from"),"fade from");
  fade.to=json_number(entry.at("to"),"fade to");
  if(entry.has("color")){
   Vec3 color=read_vec3(entry.at("color"),"fade color");
   fade.color={color.x,color.y,color.z};
  }
  movie.fades.push_back(fade);
 }
}
inline void validate_creature_actions(const Json& scene,unsigned ticks){
 if(!scene.has("creature_actions"))return;
 const Json& list=scene.at("creature_actions");
 if(list.kind!=Json::Kind::Array||list.items.size()>64)throw std::invalid_argument("creature_actions must be an array of at most 64 entries");
 std::map<std::string,std::string> assets;
 if(scene.has("set_assets")&&scene.at("set_assets").kind==Json::Kind::Array){
  for(const Json& entry:scene.at("set_assets").items){
   if(!entry.has("id"))continue;
   const auto id=json_string(entry.at("id"),"set asset id");
   if(!valid_identifier(id))throw std::invalid_argument("invalid set asset id");
   if(assets.count(id))throw std::invalid_argument("duplicate set asset id: "+id);
   assets[id]=json_string(entry.at("kind"),"asset kind");
  }
 }
 std::set<std::string> actorIds;
 if(scene.has("actors")&&scene.at("actors").kind==Json::Kind::Array){
  for(const Json& actor:scene.at("actors").items)if(actor.kind==Json::Kind::Object&&actor.has("id"))actorIds.insert(actor.at("id").text);
 }
 std::map<std::string,std::vector<std::pair<unsigned,unsigned>>> spans;
 for(const Json& entry:list.items){
  json_check_keys(entry,{"asset","kind","begin","end","destination","target"},"creature action");
  const auto asset=json_string(entry.at("asset"),"creature action asset");
  auto found=assets.find(asset);
  if(found==assets.end())throw std::invalid_argument("unknown creature action asset: "+asset);
  const auto* capability=find_creature(found->second);
  if(!capability)throw std::invalid_argument("asset kind has no creature registry entry: "+found->second);
  const auto kind=json_string(entry.at("kind"),"creature action kind");
  if(std::find(capability->actions.begin(),capability->actions.end(),kind)==capability->actions.end())throw std::invalid_argument("unsupported creature action kind: "+kind);
  if(entry.has("target")){
   const auto target=json_string(entry.at("target"),"creature action target");
   if(!actorIds.count(target))throw std::invalid_argument("unknown creature action target: "+target);
  }else if(kind=="face")throw std::invalid_argument("face creature action requires target");
  unsigned begin=static_cast<unsigned>(json_integer(entry.at("begin"),"creature action begin",0,ticks));
  unsigned end=static_cast<unsigned>(json_integer(entry.at("end"),"creature action end",1,ticks));
  if(begin>=end)throw std::invalid_argument("creature action bounds");
  if(entry.has("destination")){
   auto destination=read_vec3(entry.at("destination"),"creature action destination");
   if(!std::isfinite(destination.x)||!std::isfinite(destination.y)||!std::isfinite(destination.z)||std::abs(destination.x)>30||std::abs(destination.z)>30||destination.y<0||destination.y>30)
    throw std::invalid_argument("creature action destination out of bounds");
  }else if(kind=="move")throw std::invalid_argument("move creature action requires destination");
  for(auto& span:spans[asset])if(begin<span.second&&span.first<end)throw std::invalid_argument("overlapping creature actions");
  spans[asset].push_back({begin,end});
 }
}
inline void append_obstacles(const Json& scene,std::vector<NavObstacle>& obstacles){
 if(scene.has("set_assets")){
  const Json& list=scene.at("set_assets");
  if(list.kind!=Json::Kind::Array||list.items.size()>224)throw std::invalid_argument("set_assets must be an array of at most 224 entries");
  for(const Json& entry:list.items){
   json_check_keys(entry,{"kind","position","color","scale","yaw","behavior","id"},"set asset");
   std::string kind=json_string(entry.at("kind"),"asset kind");
   if(entry.has("id")){
    const auto assetId=json_string(entry.at("id"),"set asset id");
    if(!valid_identifier(assetId))throw std::invalid_argument("invalid set asset id");
   }
   Vec3 position=entry.has("position")?read_vec3(entry.at("position"),"asset position"):Vec3{0,0,0};
   Vec3 rgb=entry.has("color")?read_vec3(entry.at("color"),"asset color"):Vec3{0.5,0.4,0.3};
   double scale=entry.has("scale")?json_number(entry.at("scale"),"asset scale"):1.0;
   if(entry.has("yaw"))(void)json_number(entry.at("yaw"),"asset yaw");
    if(entry.has("behavior")){const auto behavior=json_string(entry.at("behavior"),"asset behavior");if(behavior!="guard"&&behavior!="patrol"&&behavior!="idle")throw std::invalid_argument("unsupported asset behavior: "+behavior);}
   auto parts=prop_asset(kind,scale,{rgb.x,rgb.y,rgb.z});
   obstacles.push_back({position,asset_footprint(parts)});
  }
 }
 if(scene.has("layout")){
  const Json& layout=scene.at("layout");
  json_check_keys(layout,{"requests","seed","extent"},"layout");
  const Json& requests=layout.at("requests");
  if(requests.kind!=Json::Kind::Array||requests.items.size()>128)throw std::invalid_argument("layout requests must be an array of at most 128 entries");
  std::vector<LayoutRequest> parsed;
  for(const Json& entry:requests.items){
   json_check_keys(entry,{"kind","scale","color"},"layout request");
   std::string kind=json_string(entry.at("kind"),"layout request kind");
   double scale=json_number(entry.at("scale"),"layout request scale");
   Vec3 rgb=read_vec3(entry.at("color"),"layout request color");
   (void)prop_asset(kind,scale,{rgb.x,rgb.y,rgb.z});
   parsed.push_back({kind,scale,{rgb.x,rgb.y,rgb.z}});
  }
  unsigned seed=layout.has("seed")?static_cast<unsigned>(json_integer(layout.at("seed"),"layout seed",0,4294967295LL)):42u;
  double extent=layout.has("extent")?json_number(layout.at("extent"),"layout extent"):8.0;
  for(const auto& item:layout_set(parsed,seed,extent))obstacles.push_back({item.position,item.radius});
 }
}
inline bool safe_audio_ref(std::string_view path){
 if(!path.starts_with("res://audio/")||path.size()>240)return false;
 for(unsigned char c:path)if(c<0x21||c>0x7e||c=='\\')return false;
 return path.find("..")==std::string_view::npos;
}
inline void validate_visual_style(const Json& scene){
 if(!scene.has("visual_style"))return;
 const auto& style=json_string(scene.at("visual_style"),"visual_style");
 const auto& styles=supported_visual_styles();
 if(std::find(styles.begin(),styles.end(),style)==styles.end())throw std::invalid_argument("unsupported visual_style: "+style);
}
inline void validate_scene_audio(const Json& scene,unsigned ticks){
 if(scene.has("music")){
  const auto& path=json_string(scene.at("music"),"scene music");
  if(!safe_audio_ref(path))throw std::invalid_argument("unsafe scene music path");
 }
 if(scene.has("sfx")){
  const auto& list=scene.at("sfx");
  if(list.kind!=Json::Kind::Array||list.items.size()>128)throw std::invalid_argument("sfx must be an array of at most 128 entries");
  for(const auto& entry:list.items){
   json_check_keys(entry,{"tick","audio"},"sfx event");
   (void)json_integer(entry.at("tick"),"sfx tick",0,ticks);
   const auto& path=json_string(entry.at("audio"),"sfx audio");
   if(!safe_audio_ref(path))throw std::invalid_argument("unsafe sfx audio path");
  }
 }
}
inline void validate_optional_collections(const Json& scene){
 if(scene.has("dialogue")){
  const Json& dialogue=scene.at("dialogue");
  if(dialogue.kind!=Json::Kind::Array||dialogue.items.size()>10000)throw std::invalid_argument("dialogue must be an array of at most 10000 entries");
  for(const Json& line:dialogue.items)if(line.kind!=Json::Kind::Object)throw std::invalid_argument("dialogue line must be an object");
 }
 if(scene.has("shots")){
  const Json& shots=scene.at("shots");
  if(shots.kind!=Json::Kind::Array||shots.items.size()>10000)throw std::invalid_argument("shots must be an array of at most 10000 entries");
  for(const Json& shot:shots.items)if(shot.kind!=Json::Kind::Object)throw std::invalid_argument("shot must be an object");
 }
 if(scene.has("dialogue_mode"))(void)json_string(scene.at("dialogue_mode"),"dialogue_mode");
}
}

inline Json resolve_story_document(const Json& input){
 using namespace story_document_detail;
 json_check_keys(input,{"schema","appearances","scenes"},"story");
 if(input.has("schema")&&json_string(input.at("schema"),"story schema")!=std::string(kStorySchema))
  throw std::invalid_argument("unsupported story schema");
 const Json* rootAppearances=input.find("appearances");
 if(rootAppearances){
  if(rootAppearances->kind!=Json::Kind::Object)throw std::invalid_argument("story appearances must be an object");
  (void)read_roles(rootAppearances,Json::object());
 }
 const Json& sceneList=input.at("scenes");
 if(sceneList.kind!=Json::Kind::Array||sceneList.items.empty()||sceneList.items.size()>128)
  throw std::invalid_argument("story scenes must contain 1-128 entries");

 StoryContinuity continuity;
 std::set<std::string> sceneIds;
 std::map<std::string,std::pair<std::string,std::uint32_t>> locationWorlds;
 unsigned storyFps=0;
 bool haveFps=false;
 Json output=Json::object();
 if(input.has("schema"))output.set("schema",input.at("schema"));
 if(rootAppearances)output.set("appearances",*rootAppearances);
 Json resolvedScenes=Json::array();
 for(std::size_t index=0;index<sceneList.items.size();++index){
  const std::string label="story scene "+std::to_string(index+1);
  try{
   Json scene=sceneList.items[index];
   json_check_keys(scene,{"id","location","world","version","fps","ticks","navigation","dialogue_mode","actors","actions",
    "objects","object_events","shots","fades","dialogue","appearances","set_assets","layout","creature_actions","music","sfx","visual_style"},"scene");
   if(scene.at("id").kind!=Json::Kind::String||scene.at("location").kind!=Json::Kind::String)throw std::invalid_argument("id and location must be strings");
   std::string id=scene.at("id").text,location=scene.at("location").text;
   if(!valid_story_name(id))throw std::invalid_argument("invalid scene id");
   if(!sceneIds.insert(id).second)throw std::invalid_argument("duplicate scene id: "+id);
   if(!valid_story_name(location))throw std::invalid_argument("invalid location id");
   if(json_integer(scene.at("version"),"version",1,1)!=1)throw std::invalid_argument("unsupported version");
   unsigned fps=static_cast<unsigned>(json_integer(scene.at("fps"),"fps",1,120));
   if(haveFps&&fps!=storyFps)throw std::invalid_argument("all scenes must share fps");
   storyFps=fps;haveFps=true;
   unsigned ticks=static_cast<unsigned>(json_integer(scene.at("ticks"),"ticks",1,18000));
   bool navigation=scene.has("navigation")?json_bool(scene.at("navigation"),"navigation"):false;
   validate_optional_collections(scene);
   validate_scene_audio(scene,ticks);
   validate_visual_style(scene);
   if(scene.has("set_assets")||scene.has("layout")){
    std::vector<NavObstacle> assetValidation;
    append_obstacles(scene,assetValidation);
   }
   validate_creature_actions(scene,ticks);
   if(scene.has("appearances"))(void)read_roles(nullptr,scene);
   if(rootAppearances)scene.set("appearances",*rootAppearances);
   WorldRecipe world=read_world(scene);
   auto worldKey=std::make_pair(world.biome,world.seed);
   auto locationWorld=locationWorlds.find(location);
   if(locationWorld!=locationWorlds.end()&&locationWorld->second!=worldKey)
    throw std::invalid_argument("location biome/seed cannot change: "+location);
   locationWorlds.emplace(location,worldKey);

   auto roles=read_roles(rootAppearances,scene);
   MovieIR movie;
   movie.version=1;movie.fps=fps;movie.ticks=ticks;
   std::vector<bool> hasStart;
   read_actor_entries(scene,roles,movie,hasStart);
   for(std::size_t i=0;i<movie.actors.size();++i){
    const auto& actor=movie.actors[i];
    auto state=continuity.actors.find(actor.id);
    bool canInherit=state!=continuity.actors.end()&&state->second.spots.count(location);
    if(!hasStart[i]&&!canInherit)throw std::invalid_argument("actor start required: "+actor.id);
   }
   const auto registry=default_capabilities();
   read_actions(scene,registry,movie);
   read_fades(scene,movie);
   std::size_t posesBefore=movie.poses.size();
   apply_story_actor_state(continuity,location,movie);
   for(std::size_t p=posesBefore;p<movie.poses.size();++p){
    const auto& pose=movie.poses[p];
    append_face_action(scene,pose.actor,pose.begin,pose.end,pose.value.x);
   }
   Json& actorNodes=scene.at("actors");
   for(std::size_t i=0;i<movie.actors.size();++i){
    auto& node=actorNodes.items[i];
    const auto& actor=movie.actors[i];
    node.set("start",write_vec3(actor.start));
    set_optional_bool(node,"sword",actor.sword);
    set_optional_bool(node,"zombie",actor.zombie);
    set_optional_bool(node,"downed",actor.downed);
   }

   std::set<std::string> presentActors;
   for(const auto& actor:movie.actors)presentActors.insert(actor.id);
   std::vector<ObjectIR> objects;
   std::vector<ObjectEvent> events;
   read_objects(scene,location,continuity,objects);
   apply_story_object_state(continuity,location,presentActors,objects);
   read_object_events(scene,events);

   if(navigation){
    auto obstacles=generate_stage(world).obstacles;
    append_obstacles(scene,obstacles);
    movie=route_movie(std::move(movie),Navigator(std::move(obstacles)));
   }
   auto timeline=compile_movie(movie);
   auto objectFrames=compile_objects(timeline,objects,events);

   commit_story_actor_state(continuity,location,timeline);

   if(scene.has("objects")){
    Json& objectNodes=scene.at("objects");
    for(std::size_t i=0;i<objects.size();++i){
     auto& node=objectNodes.items[i];
     node.set("position",write_vec3(objects[i].position));
     if(objects[i].owner.empty())node.erase("owner");
     else node.set("owner",Json::string_value(objects[i].owner));
    }
    commit_story_object_state(continuity,location,objectFrames.back());
   }
   resolvedScenes.items.push_back(std::move(scene));
  }catch(const std::exception& error){
   throw std::invalid_argument(label+": "+error.what());
  }
 }
 output.set("scenes",std::move(resolvedScenes));
 return output;
}
inline std::string resolve_story_json(std::string_view input){
 return write_json(resolve_story_document(parse_json(input)));
}
}
