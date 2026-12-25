#include "core.hpp"
#include "assets.hpp"
#include "asset_import.hpp"
#include "layout.hpp"
#include "navigation.hpp"
#include "stage.hpp"
#include <godot_cpp/variant/color.hpp>
#include "world.hpp"
#include "choreography.hpp"
#include "movie_ir.hpp"
#include "capabilities.hpp"
#include "objects.hpp"
#include "shots.hpp"
#include "director.hpp"
#include "composition.hpp"
#include "planner.hpp"
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/godot.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <cmath>
#include <filesystem>
#include <initializer_list>
#include <string>
using namespace godot;
class CineForgeBridge : public RefCounted {
 GDCLASS(CineForgeBridge, RefCounted)
 static void check_keys(Dictionary value,std::initializer_list<const char*> allowed,const char* label){
  Array keys=value.keys();
  for(int i=0;i<keys.size();++i){
   if(keys[i].get_type()!=Variant::STRING)throw std::invalid_argument(std::string(label)+" key");
   String key=keys[i];bool known=false;
   for(const char* name:allowed)if(key==String(name)){known=true;break;}
   if(!known)throw std::invalid_argument(std::string("unknown ")+label+" field");
  }
 }
 static std::string read_text(Dictionary value,const char* key,bool required=true){
  if(!value.has(key)){if(required)throw std::invalid_argument(std::string("missing ")+key);return {};}
  if(value[key].get_type()!=Variant::STRING)throw std::invalid_argument(std::string(key)+" must be a string");
  String text=value[key];return std::string(text.utf8().get_data());
 }
 static cineforge::AssetProvenance read_provenance(Dictionary value){
  check_keys(value,{"import_id","source_type","validation_hash","license","author","requires_anim_support","version"},"provenance");
  cineforge::AssetProvenance p;
  p.import_id=read_text(value,"import_id");
  p.source_type=read_text(value,"source_type",false);
  if(p.source_type.empty())p.source_type="local_path";
  p.validation_hash=read_text(value,"validation_hash");
  p.license=read_text(value,"license");p.author=read_text(value,"author");
  if(value.has("requires_anim_support")){
   if(value["requires_anim_support"].get_type()!=Variant::BOOL)throw std::invalid_argument("requires_anim_support must be a boolean");
   p.requires_anim_support=bool(value["requires_anim_support"]);
  }
  if(value.has("version")){
   Variant version=value["version"];
   if(version.get_type()!=Variant::INT)throw std::invalid_argument("provenance version must be an integer");
   int64_t n=version;if(n<0||n>std::numeric_limits<unsigned>::max())throw std::invalid_argument("provenance version out of range");
   p.version=static_cast<unsigned>(n);
  }
  return p;
 }
 static cineforge::Vec3 read_recipe_vec(Variant value,const char* key){
  if(value.get_type()!=Variant::ARRAY)throw std::invalid_argument(std::string(key)+" must be a three-number array");
  Array a=value;if(a.size()!=3)throw std::invalid_argument(std::string(key)+" must have three numbers");
  for(int i=0;i<3;++i)if(a[i].get_type()!=Variant::INT&&a[i].get_type()!=Variant::FLOAT)throw std::invalid_argument(std::string(key)+" must be numeric");
  return {double(a[0]),double(a[1]),double(a[2])};
 }
 static cineforge::TextureReference read_texture(Dictionary value){
  check_keys(value,{"path","provenance"},"texture");
  if(!value.has("provenance")||value["provenance"].get_type()!=Variant::DICTIONARY)throw std::invalid_argument("texture provenance is required");
  Dictionary provenance=value["provenance"];
  return {read_text(value,"path"),read_provenance(provenance)};
 }
 static cineforge::MeshReference read_mesh(Dictionary value){
  check_keys(value,{"path","provenance","attach","offset","scale","color"},"mesh");
  if(!value.has("provenance")||value["provenance"].get_type()!=Variant::DICTIONARY)throw std::invalid_argument("mesh provenance is required");
  Dictionary provenance=value["provenance"];
  cineforge::MeshReference mesh;mesh.path=read_text(value,"path");mesh.provenance=read_provenance(provenance);
  if(value.has("attach"))mesh.attach=read_text(value,"attach");
  if(value.has("offset"))mesh.offset=read_recipe_vec(value["offset"],"mesh offset");
  if(value.has("scale")){
   Variant scale=value["scale"];if(scale.get_type()!=Variant::INT&&scale.get_type()!=Variant::FLOAT)throw std::invalid_argument("mesh scale must be numeric");
   mesh.scale=double(scale);
  }
  if(value.has("color")){
   auto c=read_recipe_vec(value["color"],"mesh color");mesh.color={c.x,c.y,c.z};
  }
  return mesh;
 }
 static cineforge::WorldRecipe read_world(Dictionary recipe){
  cineforge::WorldRecipe r;
  auto name=[&](const char* key,std::string fallback){
   if(!recipe.has(key))return fallback;
   if(recipe[key].get_type()!=Variant::STRING)throw std::invalid_argument("world string");
   String value=recipe[key];return std::string(value.utf8().get_data());
  };
  r.biome=name("biome",r.biome);r.time=name("time",r.time);r.weather=name("weather",r.weather);
  if(recipe.has("seed")){
   Variant v=recipe["seed"];
   if(v.get_type()!=Variant::INT&&v.get_type()!=Variant::FLOAT)throw std::invalid_argument("world seed");
   double seed=v;
   if(!std::isfinite(seed)||seed<0||seed>4294967295.0||std::floor(seed)!=seed)throw std::invalid_argument("world seed");
   r.seed=static_cast<std::uint32_t>(seed);
  }
  if(recipe.has("fog")){
   if(recipe["fog"].get_type()!=Variant::BOOL)throw std::invalid_argument("world fog");
   r.fog=bool(recipe["fog"]);
  }
  cineforge::validate_world(r);return r;
 }
protected:
 static void _bind_methods(){
 ClassDB::bind_method(D_METHOD("stage_geometry","recipe"), &CineForgeBridge::stage_geometry);
 ClassDB::bind_method(D_METHOD("layout_set","requests","seed","extent"), &CineForgeBridge::layout_set);
 ClassDB::bind_method(D_METHOD("prop_asset","kind","scale","color"), &CineForgeBridge::prop_asset);
  ClassDB::bind_method(D_METHOD("character_asset","recipe"), &CineForgeBridge::character_asset);
  ClassDB::bind_method(D_METHOD("verify_character_imports","recipe"), &CineForgeBridge::verify_character_imports);
 ClassDB::bind_method(D_METHOD("role_contract","role"), &CineForgeBridge::role_contract);
 ClassDB::bind_method(D_METHOD("capability_manifest"), &CineForgeBridge::capability_manifest);
 ClassDB::bind_method(D_METHOD("compile_scene","document"), &CineForgeBridge::compile_scene);
 ClassDB::bind_method(D_METHOD("encounter","separation","gap","seconds","fps"), &CineForgeBridge::encounter);
 ClassDB::bind_method(D_METHOD("generate_world","seed","count","extent"), &CineForgeBridge::generate_world);
 ClassDB::bind_method(D_METHOD("humanoid","height"), &CineForgeBridge::humanoid);
 ClassDB::bind_method(D_METHOD("walk","start","end","seconds","fps"), &CineForgeBridge::walk);
 }
 static cineforge::CharacterRecipe read_character_recipe(Dictionary recipe){
   check_keys(recipe,{"skin","shirt","pants","hair","build","height","role","voice","accessories","asset_ref","asset_sha256","texture","mesh"},"character recipe");
  cineforge::CharacterRecipe r;
  auto color=[&](const char* key,cineforge::Color fallback){
   if(!recipe.has(key))return fallback;
   Variant v=recipe[key];
   if(v.get_type()!=Variant::ARRAY)throw std::invalid_argument("color");
   Array a=v;
   if(a.size()!=3)throw std::invalid_argument("color");
   for(int i=0;i<3;++i)if(a[i].get_type()!=Variant::INT&&a[i].get_type()!=Variant::FLOAT)throw std::invalid_argument("color");
   return cineforge::Color{double(a[0]),double(a[1]),double(a[2])};
  };
  auto number=[&](const char* key,double fallback){
   if(!recipe.has(key))return fallback;
   Variant v=recipe[key];
   if(v.get_type()!=Variant::INT&&v.get_type()!=Variant::FLOAT)throw std::invalid_argument("number");
   double n=double(v);
   if(!std::isfinite(n))throw std::invalid_argument("number");
   return n;
  };
  auto text=[&](const char* key,std::string fallback){
   if(!recipe.has(key))return fallback;
   Variant v=recipe[key];
   if(v.get_type()!=Variant::STRING)throw std::invalid_argument("string");
   String s=v;
   return std::string(s.utf8().get_data());
  };
  r.skin=color("skin",r.skin);r.shirt=color("shirt",r.shirt);r.pants=color("pants",r.pants);r.hair=color("hair",r.hair);
  r.build=number("build",r.build);r.height=number("height",r.height);
  r.role=text("role",r.role);r.voice=text("voice",r.voice);
  if(recipe.has("accessories")){
   Variant v=recipe["accessories"];
   if(v.get_type()!=Variant::ARRAY)throw std::invalid_argument("accessories");
   Array list=v;
   if(list.size()>8)throw std::invalid_argument("accessories");
   for(int i=0;i<list.size();++i){
    if(list[i].get_type()!=Variant::STRING)throw std::invalid_argument("accessory");
    String s=list[i];
    r.accessories.push_back(std::string(s.utf8().get_data()));
   }
  }
   r.asset_ref=text("asset_ref","");r.asset_sha256=text("asset_sha256","");
   if(recipe.has("texture")){if(recipe["texture"].get_type()!=Variant::DICTIONARY)throw std::invalid_argument("texture must be a dictionary");r.texture=read_texture(recipe["texture"]);}
   if(recipe.has("mesh")){if(recipe["mesh"].get_type()!=Variant::DICTIONARY)throw std::invalid_argument("mesh must be a dictionary");r.mesh=read_mesh(recipe["mesh"]);}
   return cineforge::normalize_character_recipe(std::move(r));
 }
public:
 Dictionary capability_manifest(){
  Dictionary out;
  try{
   auto c=cineforge::planner_capabilities();
   auto strings=[](const std::vector<std::string>& values){Array out;for(const auto& value:values)out.append(String(value.c_str()));return out;};
   out["schema"]=String(c.schema.c_str());out["story_schema"]=String(c.story_schema.c_str());
   out["actions"]=strings(c.actions);out["biomes"]=strings(c.biomes);out["times"]=strings(c.times);
   out["weather"]=strings(c.weather);out["visual_styles"]=strings(c.visual_styles);out["object_events"]=strings(c.object_events);
   out["dialogue_modes"]=strings(c.dialogue_modes);out["planners"]=strings(c.planners);
   Array creatureList;
   for(const auto& cap:cineforge::default_creatures()){
    Dictionary entry;
    entry["kind"]=String(cap.kind.c_str());
    entry["behaviors"]=strings(cap.behaviors);
    entry["actions"]=strings(cap.actions);
    entry["animated"]=cap.animated;
    creatureList.append(entry);
   }
   out["creatures"]=creatureList;
   out["normalizer"]=String(c.normalizer.c_str());out["grammar_examples"]=strings(c.grammar_examples);
   out["max_actors"]=static_cast<int64_t>(c.max_actors);out["max_clauses"]=static_cast<int64_t>(c.max_clauses);
   out["min_duration_seconds"]=static_cast<int64_t>(c.min_duration_seconds);
   out["max_duration_seconds"]=static_cast<int64_t>(c.max_duration_seconds);
  }catch(const std::exception&){out.clear();}
  return out;
 }
 Dictionary role_contract(String role){
  Dictionary out;
  try{
   std::string name(role.utf8().get_data());
   if(!cineforge::valid_identifier(name))return out;
   auto c=cineforge::role_contract(name);
   out["role"]=String(c.role.c_str());
   out["torso_pitch_limit"]=c.torso_pitch_limit;
   out["head_yaw_limit"]=c.head_yaw_limit;
   out["head_pitch_limit"]=c.head_pitch_limit;
   out["head_roll_limit"]=c.head_roll_limit;
   out["primary_hand"]=String(c.primary_hand.c_str());
   out["expressions"]=c.expressions;
  }catch(const std::invalid_argument&){out.clear();}
  return out;
 }
 Dictionary stage_geometry(Dictionary recipe){
  Dictionary out;
  try{
   auto r=read_world(recipe);auto stage=cineforge::generate_stage(r);
   auto vec=[](cineforge::Vec3 p){return Vector3(p.x,p.y,p.z);};
   auto rgb=[](cineforge::Color c){return Color(c.r,c.g,c.b);};
   Array parts,props,lights;
   for(auto& p:stage.parts){Dictionary d;d["position"]=vec(p.geometry.center);d["size"]=vec(p.geometry.size);d["color"]=rgb(p.color);d["surface"]=String(p.surface.c_str());parts.append(d);}
   for(auto& p:stage.props){Dictionary d;d["kind"]=p.kind==cineforge::PropKind::tree?0:1;d["position"]=vec(p.position);d["scale"]=p.scale;props.append(d);}
   for(auto& l:stage.lights){Dictionary d;d["position"]=vec(l.position);d["color"]=rgb(l.color);d["energy"]=l.energy;d["range"]=l.range;lights.append(d);}
   out["parts"]=parts;out["props"]=props;out["lights"]=lights;out["biome"]=String(r.biome.c_str());out["time"]=String(r.time.c_str());out["fog"]=r.fog;out["weather"]=String(r.weather.c_str());
  }catch(const std::invalid_argument&){}
  return out;
 }
 Array layout_set(Array requests,int64_t seed,double extent){
 Array out;
 if(requests.size()>128||seed<0||seed>4294967295LL)return out;
 try{
 std::vector<cineforge::LayoutRequest> items;
 for(int i=0;i<requests.size();++i){if(requests[i].get_type()!=Variant::DICTIONARY)return out;Dictionary q=requests[i];String kind=q["kind"];Array rgb=q["color"];if(rgb.size()!=3)return out;items.push_back({kind.utf8().get_data(),double(q["scale"]),{double(rgb[0]),double(rgb[1]),double(rgb[2])}});}
 for(auto& item:cineforge::layout_set(items,static_cast<unsigned>(seed),extent)){Dictionary d;d["kind"]=String(item.asset.kind.c_str());d["scale"]=item.asset.scale;Array rgb;rgb.append(item.asset.color.r);rgb.append(item.asset.color.g);rgb.append(item.asset.color.b);d["color"]=rgb;Array pos;pos.append(item.position.x);pos.append(item.position.y);pos.append(item.position.z);d["position"]=pos;out.append(d);}
 }catch(const std::invalid_argument&){}return out;
 }
 Array prop_asset(String kind,double scale,Color color){
 Array out;
 try{for(auto& p:cineforge::prop_asset(kind.utf8().get_data(),scale,{color.r,color.g,color.b})){Dictionary d;d["role"]=String(p.role.c_str());d["center"]=Vector3(p.geometry.center.x,p.geometry.center.y,p.geometry.center.z);d["size"]=Vector3(p.geometry.size.x,p.geometry.size.y,p.geometry.size.z);d["color"]=Color(p.color.r,p.color.g,p.color.b);out.append(d);}}catch(const std::invalid_argument&){}return out;
 }
  Array character_asset(Dictionary recipe){
 Array out;
 try{
  for(auto& p:cineforge::character_asset(read_character_recipe(recipe))){
   Dictionary d;
   d["role"]=String(p.role.c_str());
   d["attach"]=String(p.attach.c_str());
   d["center"]=Vector3(p.geometry.center.x,p.geometry.center.y,p.geometry.center.z);
   d["size"]=Vector3(p.geometry.size.x,p.geometry.size.y,p.geometry.size.z);
   d["color"]=Color(p.color.r,p.color.g,p.color.b);
   out.append(d);
  }
  }catch(const std::invalid_argument&){out.clear();}return out;
  }
  Dictionary verify_character_imports(Dictionary recipe){
   Dictionary out;out["ok"]=false;
   try{
    auto character=read_character_recipe(recipe);
    Dictionary imports;imports["has_texture"]=false;imports["has_mesh"]=false;
    if(character.texture){
     const String root=ProjectSettings::get_singleton()->globalize_path("res://assets/characters");
     auto texture=cineforge::verify_texture(*character.texture,std::filesystem::u8path(root.utf8().get_data()));
     PackedByteArray bytes;bytes.resize(static_cast<int64_t>(texture.bytes.size()));
     for(int64_t i=0;i<static_cast<int64_t>(texture.bytes.size());++i)bytes.set(i,texture.bytes[static_cast<std::size_t>(i)]);
     Dictionary item;item["bytes"]=bytes;item["width"]=static_cast<int64_t>(texture.width);item["height"]=static_cast<int64_t>(texture.height);
     item["import_id"]=String(texture.import_id.c_str());item["sha256"]=String(texture.sha256.c_str());
     item["license"]=String(character.texture->provenance.license.c_str());item["author"]=String(character.texture->provenance.author.c_str());
     imports["texture"]=item;imports["has_texture"]=true;
    }
    if(character.mesh){
     const String root=ProjectSettings::get_singleton()->globalize_path("res://assets/characters");
     auto mesh=cineforge::verify_mesh(*character.mesh,std::filesystem::u8path(root.utf8().get_data()),character.height);
     PackedVector3Array vertices;vertices.resize(static_cast<int64_t>(mesh.vertices.size()));
     for(int64_t i=0;i<static_cast<int64_t>(mesh.vertices.size());++i){const auto& v=mesh.vertices[static_cast<std::size_t>(i)];vertices.set(i,Vector3(v.x,v.y,v.z));}
     PackedInt32Array indices;indices.resize(static_cast<int64_t>(mesh.indices.size()));
     for(int64_t i=0;i<static_cast<int64_t>(mesh.indices.size());++i)indices.set(i,static_cast<int32_t>(mesh.indices[static_cast<std::size_t>(i)]));
     Dictionary item;item["vertices"]=vertices;item["indices"]=indices;item["attach"]=String(mesh.attach.c_str());
     item["offset"]=Vector3(mesh.offset.x,mesh.offset.y,mesh.offset.z);item["scale"]=mesh.scale;item["color"]=Color(mesh.color.r,mesh.color.g,mesh.color.b);
     item["import_id"]=String(mesh.import_id.c_str());item["sha256"]=String(mesh.sha256.c_str());
     item["license"]=String(character.mesh->provenance.license.c_str());item["author"]=String(character.mesh->provenance.author.c_str());
     imports["mesh"]=item;imports["has_mesh"]=true;
    }
    out["ok"]=true;out["imports"]=imports;
   }catch(const std::exception& e){out["error"]=String(e.what());}
   return out;
  }
 Array compile_scene(Dictionary doc){
 Array out;
 try {
 auto number=[](Variant v)->unsigned { if(v.get_type()!=Variant::INT && v.get_type()!=Variant::FLOAT)throw std::invalid_argument("number"); double n=v; if(!std::isfinite(n)||n<0||n>100000||std::floor(n)!=n)throw std::invalid_argument("integer");return static_cast<unsigned>(n);};
 auto vec=[](Variant v)->cineforge::Vec3 {if(v.get_type()!=Variant::ARRAY)throw std::invalid_argument("vector");Array a=v;if(a.size()!=3)throw std::invalid_argument("vector");for(int i=0;i<3;++i)if(a[i].get_type()!=Variant::INT&&a[i].get_type()!=Variant::FLOAT)throw std::invalid_argument("coordinate");return {double(a[0]),double(a[1]),double(a[2])};};
 auto str=[](Variant v)->std::string {if(v.get_type()!=Variant::STRING)throw std::invalid_argument("string");String s=v;return s.utf8().get_data();};
 cineforge::WorldRecipe world;
 if(doc.has("world")){if(doc["world"].get_type()!=Variant::DICTIONARY)return out;Dictionary recipe=doc["world"];world=read_world(recipe);}
 auto stage=cineforge::generate_stage(world);
 cineforge::MovieIR m; m.version=number(doc["version"]);m.fps=number(doc["fps"]);m.ticks=number(doc["ticks"]);
 if(doc["actors"].get_type()!=Variant::ARRAY||doc["actions"].get_type()!=Variant::ARRAY)return out;
 Array actors=doc["actors"],actions=doc["actions"];if(actors.size()>64||actions.size()>10000||m.ticks>18000)return out;
 std::map<std::string,std::string> appearance_roles;
 if(doc.has("appearances")){
  if(doc["appearances"].get_type()!=Variant::DICTIONARY)return out;
  Dictionary recipes=doc["appearances"];
  Array recipe_ids=recipes.keys();
  for(int i=0;i<recipe_ids.size();++i){
   if(recipe_ids[i].get_type()!=Variant::STRING)return out;
   Variant entry=recipes[recipe_ids[i]];
   if(entry.get_type()!=Variant::DICTIONARY)return out;
   auto recipe=read_character_recipe(entry);
   String id=recipe_ids[i];
   appearance_roles[std::string(id.utf8().get_data())]=recipe.role;
  }
 }
 for(int i=0;i<actors.size();++i){
  if(actors[i].get_type()!=Variant::DICTIONARY)return out;
  Dictionary a=actors[i];
  auto flag=[&](const char* key){if(!a.has(key))return false;if(a[key].get_type()!=Variant::BOOL)throw std::invalid_argument("actor flag");return bool(a[key]);};
  std::string id=str(a["id"]);
  auto role_it=appearance_roles.find(id);
  m.actors.push_back({id,vec(a["start"]),flag("sword"),flag("zombie"),flag("downed"),role_it!=appearance_roles.end()?role_it->second:std::string("hero")});
 }
 auto registry=cineforge::default_capabilities();
 for(int i=0;i<actions.size();++i){if(actions[i].get_type()!=Variant::DICTIONARY)return out;Dictionary a=actions[i];registry.expand({str(a["kind"]),str(a["actor"]),number(a["begin"]),number(a["end"]),vec(a["destination"]),a.has("target")?str(a["target"]):std::string{}},m);}
 std::vector<cineforge::ObjectIR> objects;
 std::vector<cineforge::ObjectEvent> events;
 if(doc.has("objects")){if(doc["objects"].get_type()!=Variant::ARRAY)return out;Array list=doc["objects"];if(list.size()>128)return out;for(int i=0;i<list.size();++i){if(list[i].get_type()!=Variant::DICTIONARY)return out;Dictionary o=list[i];std::string owner=o.has("owner")?str(o["owner"]):std::string{};objects.push_back({str(o["id"]),vec(o["position"]),owner});}}
 if(doc.has("object_events")){if(doc["object_events"].get_type()!=Variant::ARRAY)return out;Array list=doc["object_events"];if(list.size()>10000)return out;for(int i=0;i<list.size();++i){if(list[i].get_type()!=Variant::DICTIONARY)return out;Dictionary e=list[i];events.push_back({number(e["tick"]),str(e["kind"]),str(e["object"]),str(e["actor"]),e.has("recipient")?str(e["recipient"]):std::string{}});}}
 if(doc.has("fades")){
  if(doc["fades"].get_type()!=Variant::ARRAY)return out;
  Array list=doc["fades"];if(list.size()>64)return out;
  for(int i=0;i<list.size();++i){
   if(list[i].get_type()!=Variant::DICTIONARY)return out;
   Dictionary q=list[i];check_keys(q,{"begin","end","from","to","color"},"fade");
   auto ratio=[&](const char* key){if(!q.has(key))throw std::invalid_argument("missing fade number");Variant v=q[key];if(v.get_type()!=Variant::INT&&v.get_type()!=Variant::FLOAT)throw std::invalid_argument("fade number");double d=double(v);if(!std::isfinite(d)||d<0||d>1)throw std::invalid_argument("fade ratio");return d;};
   if(!q.has("begin")||!q.has("end"))throw std::invalid_argument("fade bounds required");
   cineforge::FadeIR fade;fade.begin=number(q["begin"]);fade.end=number(q["end"]);fade.from=ratio("from");fade.to=ratio("to");
   if(q.has("color")){
    auto rgb=vec(q["color"]);if(!std::isfinite(rgb.x)||!std::isfinite(rgb.y)||!std::isfinite(rgb.z)||rgb.x<0||rgb.x>1||rgb.y<0||rgb.y>1||rgb.z<0||rgb.z>1)throw std::invalid_argument("fade color");
    fade.color={rgb.x,rgb.y,rgb.z};
   }
   m.fades.push_back(fade);
  }
 }
 if(doc.has("navigation")){
  Variant enabled=doc["navigation"];
  if(enabled.get_type()!=Variant::BOOL)throw std::invalid_argument("navigation flag");
  if(bool(enabled)){
   if(doc.has("layout"))throw std::invalid_argument("resolve layout before navigation");
   std::vector<cineforge::NavObstacle> obstacles=stage.obstacles;
   if(doc.has("set_assets")){
    Variant v=doc["set_assets"];if(v.get_type()!=Variant::ARRAY)throw std::invalid_argument("set assets");
    Array items=v;if(items.size()>224)throw std::invalid_argument("set asset limit");
    for(int i=0;i<items.size();++i){
     if(items[i].get_type()!=Variant::DICTIONARY)throw std::invalid_argument("set asset");
     Dictionary q=items[i];
     auto p=q.has("position")?vec(q["position"]):cineforge::Vec3{0,0,0};
     auto rgb=q.has("color")?vec(q["color"]):cineforge::Vec3{0.5,0.4,0.3};
     double scale=1;
     if(q.has("scale")){Variant s=q["scale"];if(s.get_type()!=Variant::INT&&s.get_type()!=Variant::FLOAT)throw std::invalid_argument("set scale");scale=double(s);}
     auto parts=cineforge::prop_asset(str(q["kind"]),scale,{rgb.x,rgb.y,rgb.z});
     obstacles.push_back({p,cineforge::asset_footprint(parts)});
    }
   }
   m=cineforge::route_movie(std::move(m),cineforge::Navigator(std::move(obstacles)));
  }
 }
 auto timeline=cineforge::compile_movie(m);
 std::vector<cineforge::ShotIR> shots;
 if(doc.has("shots")){if(doc["shots"].get_type()!=Variant::ARRAY)return out;Array list=doc["shots"];if(list.size()>10000)return out;for(int i=0;i<list.size();++i){if(list[i].get_type()!=Variant::DICTIONARY)return out;Dictionary q=list[i];check_keys(q,{"begin","end","kind","actor","blend","distance","height","side","repair"},"shot");auto opt_number=[&](const char* key,double fallback){if(!q.has(key))return fallback;Variant v=q[key];if(v.get_type()!=Variant::INT&&v.get_type()!=Variant::FLOAT)throw std::invalid_argument("shot number");double d=double(v);if(!std::isfinite(d))throw std::invalid_argument("shot number");return d;};cineforge::ShotIR shot{number(q["begin"]),number(q["end"]),str(q["kind"]),q.has("actor")?str(q["actor"]):std::string{},q.has("blend")?number(q["blend"]):0u};shot.distance=opt_number("distance",0.0);shot.height=opt_number("height",0.15);shot.side=opt_number("side",0.3);if(q.has("repair")){if(q["repair"].get_type()!=Variant::BOOL)throw std::invalid_argument("shot repair");shot.repair=bool(q["repair"]);}shots.push_back(shot);}}
 if(!doc.has("shots")){
 std::vector<cineforge::DialogueCue> cues;
 if(doc.has("dialogue")){if(doc["dialogue"].get_type()!=Variant::ARRAY)return out;Array list=doc["dialogue"];if(list.size()>10000)return out;for(int i=0;i<list.size();++i){if(list[i].get_type()!=Variant::DICTIONARY)return out;Dictionary q=list[i];cues.push_back({number(q["begin"]),number(q["end"]),str(q["actor"])});}}
 shots=cineforge::plan_shots(m,cues);
 }
 cineforge::direct_shots(timeline,shots);
 auto shot_subject=[&](unsigned tick)->std::string{
  for(const auto& shot:shots)if(tick>=shot.begin&&tick<shot.end&&shot.kind!="wide")return shot.actor;
  return {};
 };
 if(!doc.has("shots")){
 for(unsigned t=0;t<timeline.size();++t){
  auto& frame=timeline[t];
  auto subject=shot_subject(t);
  frame.camera=cineforge::compose_camera(frame.camera,frame.target,stage.props,stage.obstacles,timeline[t].actors,subject);
 }
 }else{
 for(auto& shot:shots)if(shot.repair)for(unsigned t=shot.begin;t<shot.end&&t<timeline.size();++t){
  auto& frame=timeline[t];auto subject=shot.kind!="wide"?shot.actor:std::string{};
  frame.camera=cineforge::compose_camera(frame.camera,frame.target,stage.props,stage.obstacles,timeline[t].actors,subject);
 }
 }
 cineforge::stabilize_cameras(timeline,shots,2);
 auto object_frames=cineforge::compile_objects(timeline,objects,events);
 size_t tick=0;
 for(auto& f:timeline){Dictionary d;Array samples;for(auto& a:f.actors){Dictionary x;x["id"]=String(a.id.c_str());x["role"]=String(a.role.c_str());x["position"]=Vector3(a.position.x,a.position.y,a.position.z);x["gait"]=a.gait;x["yaw"]=a.yaw;x["wave"]=a.wave;x["sword"]=a.sword;x["zombie"]=a.zombie;x["swing"]=a.swing;x["guard"]=a.guard;x["dodge"]=a.dodge;x["reaction"]=a.reaction;x["draw"]=a.draw;Dictionary pose;for(unsigned c=0;c<cineforge::kPoseChannelCount;++c){auto channel=static_cast<cineforge::PoseChannel>(c);pose[String(cineforge::channel_info(channel).name)]=a.pose.values[c];}x["pose"]=pose;x["attachment"]=String(a.attachment.c_str());x["running"]=a.running;x["jumping"]=a.jumping;x["downed"]=a.downed;x["visible"]=a.visible;x["presence_x"]=a.presence_x;samples.append(x);}d["actors"]=samples;Array props;for(auto& o:object_frames[tick++]){Dictionary p;p["id"]=String(o.id.c_str());p["owner"]=String(o.owner.c_str());p["position"]=Vector3(o.position.x,o.position.y,o.position.z);props.append(p);}d["objects"]=props;d["camera"]=Vector3(f.camera.x,f.camera.y,f.camera.z);d["target"]=Vector3(f.target.x,f.target.y,f.target.z);d["fade"]=f.fade;d["fade_color"]=Color(f.fade_color.r,f.fade_color.g,f.fade_color.b);out.append(d);}
 }catch(const std::invalid_argument&){}return out;
 }
 Array encounter(double separation,double gap,double seconds,int fps){
 Array out; if(fps<=0)return out;
 try { for(auto f:cineforge::encounter(separation,gap,seconds,fps)){
 Dictionary d; d["a"]=Vector3(f.a.x,f.a.y,f.a.z); d["b"]=Vector3(f.b.x,f.b.y,f.b.z); d["camera"]=Vector3(f.camera.x,f.camera.y,f.camera.z); d["target"]=Vector3(f.target.x,f.target.y,f.target.z); d["gait_a"]=f.gait_a; d["gait_b"]=f.gait_b; out.append(d);
 }}catch(const std::invalid_argument&){} return out;
 }
 Array generate_world(int64_t seed,int count,double extent){
 Array out; if(seed<0||seed>4294967295LL||count<0||count>10000||!std::isfinite(extent)||extent<4||extent>10000)return out;
 for(const auto& p:cineforge::generate_world(static_cast<unsigned>(seed),static_cast<unsigned>(count),extent)){
 Dictionary d; d["kind"]=p.kind==cineforge::PropKind::tree?0:1; d["position"]=Vector3(p.position.x,p.position.y,p.position.z); d["scale"]=p.scale; out.append(d);
 } return out;
 }
 Array humanoid(double h){
 Array out; if(!std::isfinite(h)||h<=0||h>100)return out;
 for(auto b:cineforge::humanoid(h)){Dictionary d;d["center"]=Vector3(b.center.x,b.center.y,b.center.z);d["size"]=Vector3(b.size.x,b.size.y,b.size.z);out.append(d);}return out;
 }
 Array walk(Vector3 a,Vector3 b,double s,int fps){
 Array out;if(!std::isfinite(s)||s<=0||fps<=0||s*fps>1000000)return out;
 for(auto f:cineforge::walk({a.x,a.y,a.z},{b.x,b.y,b.z},s,fps)){Dictionary d;d["time"]=f.time;d["position"]=Vector3(f.position.x,f.position.y,f.position.z);d["angle"]=f.limb_angle;out.append(d);}return out;
 }
};
void init(ModuleInitializationLevel l){if(l==MODULE_INITIALIZATION_LEVEL_SCENE)ClassDB::register_class<CineForgeBridge>();}
void uninit(ModuleInitializationLevel){}
extern "C" GDExtensionBool GDE_EXPORT cineforge_init(GDExtensionInterfaceGetProcAddress p,GDExtensionClassLibraryPtr l,GDExtensionInitialization* i){
 GDExtensionBinding::InitObject obj(p,l,i);obj.register_initializer(init);obj.register_terminator(uninit);obj.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);return obj.init();
}
