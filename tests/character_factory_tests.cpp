#include "assets.hpp"
#include "text_director.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace cineforge;
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F f){
 try{f();}catch(const std::invalid_argument&){return;}
 throw std::runtime_error("invalid character input accepted");
}
static bool near(double a,double b){return std::abs(a-b)<1e-9;}

int main(){try{
 // Backward-compatible base recipe remains seven parts in the original order.
 CharacterRecipe base;
 validate_character_recipe(base);
 auto parts=character_asset(base);
 const char* base_roles[]={"head","torso","left_arm","right_arm","left_leg","right_leg","hair"};
 const char* base_attach[]={"head","torso","left_arm","right_arm","left_leg","right_leg","head"};
 check(parts.size()==7,"base part count");
 for(size_t i=0;i<parts.size();++i){
  check(parts[i].role==base_roles[i],"base role order");
  check(parts[i].attach==base_attach[i],"base attachment role");
  check(valid_asset_geometry(parts[i],base.height),"base geometry bounds");
 }
 check(near(parts[0].geometry.size.x,0.3*1.8),"base head size");
 check(near(parts[1].color.r,base.shirt.r)&&near(parts[4].color.b,base.pants.b),"base colors");

 // Height, build and colors change geometry/colors deterministically.
 CharacterRecipe tall=base;tall.height=2.1;tall.build=1.2;tall.shirt={0.1,0.2,0.3};
 auto tall_parts=character_asset(tall);
 check(tall_parts[1].geometry.size.x>parts[1].geometry.size.x,"build width scaling");
 check(tall_parts[0].geometry.size.y>parts[0].geometry.size.y,"height scaling");
 check(near(tall_parts[1].color.g,0.2),"shirt color applied");
 check(near(tall_parts[0].geometry.size.y,0.3*2.1),"height head size");

 // Accessories: ordered dedupe, deterministic original geometry, pivot mapping.
 CharacterRecipe fancy=base;
 fancy.role="explorer";fancy.voice="clear";
 fancy.accessories={"shoulder_pads","hat","scarf","backpack","scarf"};
 validate_character_recipe(fancy);
 auto normalized=normalize_character_recipe(fancy);
 check(normalized.accessories.size()==4,"accessory dedupe count");
 check(normalized.accessories[0]=="shoulder_pads"&&normalized.accessories[1]=="hat"&&
       normalized.accessories[2]=="scarf"&&normalized.accessories[3]=="backpack","accessory dedupe order");
 auto fancy_parts=character_asset(fancy),again=character_asset(fancy);
 check(fancy_parts.size()==13,"accessory part count");
 check(fancy_parts.size()==again.size(),"accessory deterministic count");
 for(size_t i=0;i<fancy_parts.size();++i){
  check(fancy_parts[i].role==again[i].role&&fancy_parts[i].attach==again[i].attach,"accessory determinism role");
  check(near(fancy_parts[i].geometry.center.x,again[i].geometry.center.x)&&
        near(fancy_parts[i].geometry.center.y,again[i].geometry.center.y)&&
        near(fancy_parts[i].geometry.center.z,again[i].geometry.center.z)&&
        near(fancy_parts[i].geometry.size.x,again[i].geometry.size.x)&&
        near(fancy_parts[i].geometry.size.y,again[i].geometry.size.y)&&
        near(fancy_parts[i].geometry.size.z,again[i].geometry.size.z),"accessory deterministic geometry");
  check(valid_asset_geometry(fancy_parts[i],fancy.height),"accessory geometry bounds");
  if(i<7){
   check(fancy_parts[i].role==parts[i].role&&near(fancy_parts[i].geometry.size.y,parts[i].geometry.size.y),"base geometry preserved with accessories");
  }
 }
 int brim=-1,crown=-1,scarf=-1,pack=-1,pad_l=-1,pad_r=-1;
 for(size_t i=0;i<fancy_parts.size();++i){
  const auto& role=fancy_parts[i].role;
  if(role=="hat_brim")brim=int(i);else if(role=="hat_crown")crown=int(i);
  else if(role=="scarf")scarf=int(i);else if(role=="backpack")pack=int(i);
  else if(role=="shoulder_pad_left")pad_l=int(i);else if(role=="shoulder_pad_right")pad_r=int(i);
 }
 check(brim>=0&&crown>=0&&scarf>=0&&pack>=0&&pad_l>=0&&pad_r>=0,"accessory roles present");
 check(fancy_parts[brim].attach=="head"&&fancy_parts[crown].attach=="head","hat attaches to head");
 check(fancy_parts[scarf].attach=="torso"&&fancy_parts[pack].attach=="torso"&&
       fancy_parts[pad_l].attach=="torso"&&fancy_parts[pad_r].attach=="torso","torso accessories attach to torso");
 check(fancy_parts[brim].geometry.center.y>base.height,"hat above head");
 check(fancy_parts[pack].geometry.center.z<0&&fancy_parts[pack].geometry.center.z< -parts[1].geometry.size.z*0.5,"backpack behind torso");
 check(fancy_parts[pad_l].geometry.center.x<0&&fancy_parts[pad_r].geometry.center.x>0,"shoulder pads symmetric");
 check(near(fancy_parts[pad_l].geometry.center.x,-fancy_parts[pad_r].geometry.center.x),"shoulder pad symmetry exact");
 // Empty accessories keep exactly the legacy seven-part output.
 auto plain_parts=character_asset(base);
 check(plain_parts.size()==7&&fancy_parts[0].geometry.size.y==parts[0].geometry.size.y,"no accessory regression");

 // Role contracts fit actual rig limits and reject excess or unsupported sockets.
 for(const char* role:{"hero","villager","zombie","guardian","messenger","warrior","explorer","custom_role"}){
  auto contract=role_contract(role);
  check(contract.head_yaw_limit<=channel_info(PoseChannel::HeadYaw).maximum,"role yaw limit fits rig");
  check(contract.head_pitch_limit<=channel_info(PoseChannel::HeadPitch).maximum,"role pitch limit fits rig");
  check(contract.head_roll_limit<=channel_info(PoseChannel::HeadRoll).maximum,"role roll limit fits rig");
  check(contract.torso_pitch_limit<=kRigTorsoPitchLimit,"role torso limit conservative");
  check(contract.primary_hand=="right_hand"&&contract.expressions,"role hand and expression contract");
 }
 check(role_contract("guardian").head_yaw_limit<role_contract("hero").head_yaw_limit,"guardian yaw restraint");
 JointRequest guardian;guardian.torso_pitch=0.15;guardian.head_yaw=0.8;guardian.head_pitch=0.5;guardian.head_roll=0.4;guardian.hand="right_hand";
 validate_joint_request("guardian",guardian);
 JointRequest hero;hero.torso_pitch=0.35;hero.head_yaw=1.1;hero.head_pitch=0.6;hero.head_roll=0.5;hero.hand="left_hand";
 validate_joint_request("hero",hero);
 JointRequest bad=guardian;bad.head_yaw=0.81;rejects([&]{validate_joint_request("guardian",bad);});
 bad=guardian;bad.torso_pitch=0.16;rejects([&]{validate_joint_request("guardian",bad);});
 bad=hero;bad.head_yaw=1.5;rejects([&]{validate_joint_request("hero",bad);});
 bad=hero;bad.head_pitch=1.0;rejects([&]{validate_joint_request("hero",bad);});
 bad=hero;bad.head_roll=0.51;rejects([&]{validate_joint_request("hero",bad);});
 bad=hero;bad.torso_pitch=0.36;rejects([&]{validate_joint_request("hero",bad);});
 bad=hero;bad.head_yaw=std::numeric_limits<double>::quiet_NaN();rejects([&]{validate_joint_request("hero",bad);});
 bad=hero;bad.hand="both_hands";rejects([&]{validate_joint_request("hero",bad);});
 bad=hero;bad.hand="tail";rejects([&]{validate_joint_request("hero",bad);});
 rejects([&]{validate_joint_request("Hero",hero);});
 check(supported_rig_socket("right_hand")&&supported_rig_socket("left_hand")&&!supported_rig_socket("both_hands"),"rig sockets");

 // Role contracts are enforced dynamically on compiled poses. Head channels
 // follow the role bound while gaze offsets still reach their target; upright
 // torso pitch is capped; downed defeat poses remain exempt.
 {
  MovieIR m;m.actors={{"g",{0,0,0},false,false,false,"guardian"},{"t",{1.0,0,0}}};m.ticks=30;
  m.poses={{"g","gaze",0,30,{0,0,0},"t"}};
  auto guardian_frames=compile_movie(m);
  check(guardian_frames[10].actors[0].role=="guardian","sample carries role");
  check(near(guardian_frames[10].actors[0].pose[PoseChannel::HeadYaw],0.8),"guardian gaze yaw contract");
  check(near(guardian_frames[10].actors[0].pose[PoseChannel::GazeX],1.0),"guardian gaze eye tracking stays bounded");
  check(guardian_frames[30].actors[0].pose[PoseChannel::HeadYaw]==0.0,"guardian gaze resets");
  m.actors[0].role="hero";
  auto hero_frames=compile_movie(m);
  check(near(hero_frames[10].actors[0].pose[PoseChannel::HeadYaw],1.1),"hero gaze yaw contract");
  // Downed target pitch uses the role pitch bound too.
  MovieIR pitched;pitched.actors={{"g",{0,0,0},false,false,false,"guardian"},{"t",{0.9,0,0.1},false,false,true}};pitched.ticks=20;
  pitched.poses={{"g","gaze",0,20,{0,0,0},"t"}};
  auto gp=compile_movie(pitched);
  check(near(gp[10].actors[0].pose[PoseChannel::HeadPitch],0.5),"guardian gaze pitch contract");
  check(near(gp[10].actors[0].pose[PoseChannel::GazeY],1.0),"guardian gaze pitch eye tracking");
  pitched.actors[0].role="hero";
  check(near(compile_movie(pitched)[10].actors[0].pose[PoseChannel::HeadPitch],0.6),"hero gaze pitch contract");
  // Invalid role identifiers fail validation instead of falling back.
  pitched.actors[0].role="Guardian";
  rejects([&]{compile_movie(pitched);});
  rejects([&]{validate(pitched);});
 }
 {
  // Guardian reaction torso lean is bounded to the upright role limit, while
  // hero keeps its wider limit.
  MovieIR m;m.ticks=40;m.actors={{"attacker",{-0.6,0,0},true,false,false,"hero"},{"guard",{0.6,0,0},false,false,false,"guardian"}};
  m.combat={{"strike","attacker","guard",0,30}};
  auto guardian_frames=compile_movie(m);
  check(guardian_frames[18].actors[1].reaction>0.99,"reaction still peaks");
  check(guardian_frames[18].actors[1].pose[PoseChannel::TorsoPitch]>=-0.15-1e-9&&guardian_frames[18].actors[1].pose[PoseChannel::TorsoPitch]<-0.14,"guardian torso lean contract");
  m.actors[1].role="hero";
  auto hero_frames=compile_movie(m);
  check(hero_frames[18].actors[1].pose[PoseChannel::TorsoPitch]>=-0.35-1e-9&&hero_frames[18].actors[1].pose[PoseChannel::TorsoPitch]<-0.34,"hero torso lean contract");
  // Expressions remain available for roles that allow them.
  MovieIR expr;expr.ticks=30;expr.actors={{"g",{0,0,0},false,false,false,"guardian"}};
  expr.poses={{"g","expression",0,30,{1,0,0},"","happy"}};
  check(compile_movie(expr)[15].actors[0].pose[PoseChannel::Happy]>0.99,"guardian expression channel enabled");
 }
 {
  // Scripted fall/downed and recover poses keep their full defeat torso pose;
  // upright partners still obey the role contract.
  MovieIR m;m.ticks=60;m.actors={{"g",{0,0,0},false,false,false,"guardian"},{"e",{2,0,0},false,false,false,"explorer"}};
  m.air={{"g","fall",0,24},{"g","recover",30,54},{"e","fall",0,24},{"e","recover",30,54}};
  auto frames=compile_movie(m);
  for(size_t i=0;i<2;++i){
   check(frames[24].actors[i].downed&&frames[24].actors[i].pose[PoseChannel::TorsoPitch]>1.3,"downed defeat preserves torso pose");
   check(!frames[54].actors[i].downed&&frames[54].actors[i].pose[PoseChannel::TorsoPitch]==0.0,"recovered actor returns upright");
  }
 }
 {
  // Contract helper clamps head roll, preserves downed torso, rejects bad input.
  PoseChannels p;p[PoseChannel::HeadRoll]=0.45;p[PoseChannel::TorsoPitch]=0.3;p[PoseChannel::HeadYaw]=1.05;
  auto guardian=apply_role_contract_pose(p,"guardian",false);
  check(near(guardian[PoseChannel::HeadRoll],0.4)&&near(guardian[PoseChannel::HeadYaw],0.8)&&near(guardian[PoseChannel::TorsoPitch],0.15),"contract helper guardian limits");
  auto hero_pose=apply_role_contract_pose(p,"hero",false);
  check(near(hero_pose[PoseChannel::HeadRoll],0.45)&&near(hero_pose[PoseChannel::HeadYaw],1.05)&&near(hero_pose[PoseChannel::TorsoPitch],0.3),"contract helper hero limits");
  auto downed=apply_role_contract_pose(p,"guardian",true);
  check(near(downed[PoseChannel::TorsoPitch],0.3)&&near(downed[PoseChannel::HeadYaw],0.8),"downed contract helper exemption");
  PoseChannels bad=p;bad[PoseChannel::HeadYaw]=std::numeric_limits<double>::quiet_NaN();
  rejects([&]{apply_role_contract_pose(bad,"guardian",false);});
  rejects([&]{apply_role_contract_pose(p,"Guardian",false);});
  rejects([&]{apply_role_contract_pose(p,"bad-role",false);});
 }

 // Strict recipe validation rejects unsupported values with no silent fallback.
 auto bad_recipe=[&](auto mutate){
  CharacterRecipe r;mutate(r);
  rejects([&]{validate_character_recipe(r);});
  rejects([&]{character_asset(r);});
 };
 bad_recipe([](auto& r){r.height=0.49;});bad_recipe([](auto& r){r.height=3.01;});
 bad_recipe([](auto& r){r.height=std::numeric_limits<double>::quiet_NaN();});
 bad_recipe([](auto& r){r.height=std::numeric_limits<double>::infinity();});
 bad_recipe([](auto& r){r.build=0.69;});bad_recipe([](auto& r){r.build=1.31;});
 bad_recipe([](auto& r){r.build=std::numeric_limits<double>::quiet_NaN();});
 bad_recipe([](auto& r){r.skin={-0.01,0.5,0.5};});
 bad_recipe([](auto& r){r.shirt={1.01,0.5,0.5};});
 bad_recipe([](auto& r){r.pants={0.5,std::numeric_limits<double>::quiet_NaN(),0.5};});
 bad_recipe([](auto& r){r.hair={0.5,0.5,2.0};});
 bad_recipe([](auto& r){r.role="";});bad_recipe([](auto& r){r.role="Warrior";});
 bad_recipe([](auto& r){r.role="bad-role";});bad_recipe([](auto& r){r.role=std::string(33,'a');});
 bad_recipe([](auto& r){r.voice="robot";});bad_recipe([](auto& r){r.voice="";});
 bad_recipe([](auto& r){r.accessories={"cape"};});
 bad_recipe([](auto& r){r.accessories=std::vector<std::string>(9,"scarf");});
 // Duplicate accessories are normalized, not an error.
 {
  CharacterRecipe r;r.accessories={"hat","hat"};validate_character_recipe(r);
  check(normalize_character_recipe(r).accessories.size()==1,"duplicate accessories normalized");
 }
 // Imported asset references: safe preparation rules reject unsafe paths/digests,
 // and even a well-formed reference is explicitly unsupported in this increment.
 const std::string digest(64,'a');
 validate_local_asset_reference("assets/characters/hero.glb",digest);
 rejects([&]{validate_local_asset_reference("/etc/passwd",digest);});
 rejects([&]{validate_local_asset_reference("C:/assets/hero.glb",digest);});
 rejects([&]{validate_local_asset_reference("C:\\assets\\hero.glb",digest);});
 rejects([&]{validate_local_asset_reference("../hero.glb",digest);});
 rejects([&]{validate_local_asset_reference("assets/../hero.glb",digest);});
 rejects([&]{validate_local_asset_reference("https://example.com/hero.glb",digest);});
 rejects([&]{validate_local_asset_reference("file:///hero.glb",digest);});
 rejects([&]{validate_local_asset_reference("assets//hero.glb",digest);});
 rejects([&]{validate_local_asset_reference("assets/./hero.glb",digest);});
 rejects([&]{validate_local_asset_reference("assets/hero file.glb",digest);});
 rejects([&]{validate_local_asset_reference("",digest);});
 rejects([&]{validate_local_asset_reference(std::string(241,'a'),digest);});
 rejects([&]{validate_local_asset_reference("assets/hero.glb",std::string(63,'a'));});
 rejects([&]{validate_local_asset_reference("assets/hero.glb",std::string(64,'g'));});
 bad_recipe([&](auto& r){r.asset_ref="assets/hero.glb";});
 bad_recipe([&](auto& r){r.asset_ref="assets/hero.glb";r.asset_sha256=digest;});
 bad_recipe([&](auto& r){r.asset_ref="../hero.glb";r.asset_sha256=digest;});
 bad_recipe([&](auto& r){r.asset_sha256=digest;});

 // Registry: stable IDs, duplicate/malformed ID rejection, normalized storage.
 CharacterRegistry registry;
 CharacterRecipe registered;registered.role="guardian";registered.accessories={"scarf","scarf"};
 const auto& stored=registry.add("ada",registered);
 check(registry.size()==1&&registry.contains("ada")&&!registry.contains("ben"),"registry membership");
 check(registry.at("ada").role=="guardian"&&stored.accessories.size()==1,"registry lookup and normalize");
 rejects([&]{registry.add("ada",registered);});
 rejects([&]{registry.add("",registered);});
 rejects([&]{registry.add("Ada",registered);});
 rejects([&]{registry.add("ada-1",registered);});
 rejects([&]{registry.add("ada 1",registered);});
 rejects([&]{registry.add(std::string(33,'a'),registered);});
 rejects([&]{registry.add("ada!",registered);});
 bool missing=false;try{registry.at("missing");}catch(const std::out_of_range&){missing=true;}
 check(missing,"registry unknown id");
 CharacterRecipe second;second.voice="whisper";registry.add("ben",second);
 check(registry.all().size()==2&&registry.all().begin()->first=="ada","registry stable ordering");

 // Planner role defaults preserve legacy hero/zombie/villager visuals while
 // emitting optional metadata for new roles.
 auto legacy=plan_text("A hero meets a zombie. The hero says \"Stay back!\". The zombie waves.",9);
 check(legacy.appearances.at("zombie").skin.g>legacy.appearances.at("zombie").skin.r,"legacy zombie color");
 check(legacy.appearances.at("zombie").build==1.08&&legacy.appearances.at("zombie").accessories.empty(),"legacy zombie proportions");
 check(legacy.appearances.at("hero").role=="hero"&&near(legacy.appearances.at("hero").height,1.8)&&legacy.appearances.at("hero").accessories.empty(),"legacy hero recipe");
 auto roles=plan_text("Scene in village named haven at dusk. A warrior named Kael. An explorer named Mira. Kael waves. Mira says \"Ready?\".",10);
 auto& kael=roles.appearances.at("kael");auto& mira=roles.appearances.at("mira");
 check(kael.role=="warrior"&&!kael.accessories.empty()&&kael.height>1.8,"warrior role defaults");
 check(mira.role=="explorer"&&mira.accessories.size()>=2&&mira.height<1.8,"explorer role defaults");
 check(roles.scenes[0].movie.actors[0].role=="warrior"&&roles.scenes[0].movie.actors[1].role=="explorer","planner actor roles carried into timeline");
 validate_character_recipe(kael);validate_character_recipe(mira);
 auto json=story_json(roles);
 check(json.find("\"role\":\"warrior\"")!=std::string::npos,"role metadata serialized");
 check(json.find("\"accessories\":[")!=std::string::npos,"accessories serialized");
 check(json.find("\"height\":")!=std::string::npos,"height serialized");
 check(json==story_json(plan_text("Scene in village named haven at dusk. A warrior named Kael. An explorer named Mira. Kael waves. Mira says \"Ready?\".",10)),"planner deterministic metadata");
 auto legacy_json=story_json(legacy);
 check(legacy_json.find("\"role\":\"zombie\"")!=std::string::npos,"non-default role serialized");
 check(legacy_json.find("\"accessories\":")==std::string::npos,"legacy recipe has no accessory field");
 std::cout<<"character factory tests passed\n";
 return 0;
}catch(const std::exception& e){std::cerr<<"character factory tests failed: "<<e.what()<<'\n';return 1;}}
