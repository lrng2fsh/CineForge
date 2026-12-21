#pragma once
#include "core.hpp"
#include "animation.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
namespace cineforge {
struct Color { double r,g,b; };
struct AssetPart { std::string role; Block geometry; Color color; std::string attach="actor"; };
struct AssetProvenance {
 std::string import_id;
 std::string source_type="local_path";
 std::string validation_hash;
 std::string license;
 std::string author;
 bool requires_anim_support=false;
 unsigned version=1;
};
struct TextureReference { std::string path; AssetProvenance provenance; };
struct MeshReference {
 std::string path;
 AssetProvenance provenance;
 std::string attach="torso";
 Vec3 offset{0,0,0};
 double scale=1.0;
 Color color{0.78,0.78,0.80};
};
struct CharacterRecipe {
 double height=1.8,build=1;
 Color skin{0.65,0.45,0.32},shirt{0.2,0.4,0.8},pants{0.2,0.2,0.25},hair{0.15,0.1,0.06};
 std::string role="hero";
 std::string voice="neutral";
 std::vector<std::string> accessories;
 // Verified local imports. Structural validation happens here; file/hash
 // verification lives in asset_import.hpp and must run before rendering.
 std::optional<TextureReference> texture;
 std::optional<MeshReference> mesh;
 // Legacy flat fields exist only to reject unsupported references explicitly.
 std::string asset_ref;
 std::string asset_sha256;
};
inline bool valid_color(Color c){return std::isfinite(c.r)&&std::isfinite(c.g)&&std::isfinite(c.b)&&c.r>=0&&c.r<=1&&c.g>=0&&c.g<=1&&c.b>=0&&c.b<=1;}
inline bool valid_identifier(std::string_view s){
 if(s.empty()||s.size()>32)return false;
 for(unsigned char c:s)if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'))return false;
 return true;
}
inline bool supported_voice(std::string_view v){return v=="neutral"||v=="clear"||v=="deep"||v=="whisper";}
inline bool supported_accessory(std::string_view a){return a=="hat"||a=="scarf"||a=="backpack"||a=="shoulder_pads";}
inline std::vector<std::string> normalized_accessories(const std::vector<std::string>& in){
 if(in.size()>8)throw std::invalid_argument("too many character accessories");
 std::vector<std::string> out;
 for(const auto& a:in){
  if(!supported_accessory(a))throw std::invalid_argument("unknown character accessory: "+a);
  if(std::find(out.begin(),out.end(),a)==out.end())out.push_back(a);
 }
 return out;
}
// Role contracts bound head and upright torso pose channels for each role.
// apply_role_contract_pose() enforces them in native compilation; the Godot
// adapter applies the same limits from the compiled pose and role metadata.
// Scripted downed/fall torso poses are intentionally exempt.
inline constexpr double kRigHeadYawLimit=1.1;
inline constexpr double kRigHeadPitchLimit=0.6;
inline constexpr double kRigHeadRollLimit=0.5;
inline constexpr double kRigTorsoPitchLimit=0.35;
struct RoleContract {
 std::string role;
 double torso_pitch_limit=0.35,head_yaw_limit=1.10,head_pitch_limit=0.60,head_roll_limit=0.50;
 std::string primary_hand="right_hand";
 bool expressions=true;
};
inline RoleContract role_contract(const std::string& role){
 RoleContract c;c.role=role;
 if(role=="guardian"){c.torso_pitch_limit=0.15;c.head_yaw_limit=0.80;c.head_pitch_limit=0.50;c.head_roll_limit=0.40;}
 else if(role=="messenger"){c.torso_pitch_limit=0.20;c.head_yaw_limit=1.00;c.head_pitch_limit=0.55;c.head_roll_limit=0.45;}
 else if(role=="warrior"){c.torso_pitch_limit=0.30;c.head_yaw_limit=1.00;c.head_pitch_limit=0.55;c.head_roll_limit=0.45;}
 else if(role=="explorer"){c.torso_pitch_limit=0.25;c.head_yaw_limit=1.00;c.head_pitch_limit=0.55;c.head_roll_limit=0.45;}
 // hero, villager, zombie and unknown roles keep the conservative rig defaults.
 return c;
}
inline bool supported_rig_socket(std::string_view s){
 return s=="left_hand"||s=="right_hand"||s=="left_arm"||s=="right_arm"||s=="left_leg"||s=="right_leg";
}
struct JointRequest {
 double torso_pitch=0,head_yaw=0,head_pitch=0,head_roll=0;
 std::string hand;
 bool expression=false;
};
inline void validate_joint_request(const std::string& role,const JointRequest& req){
 if(!valid_identifier(role))throw std::invalid_argument("invalid role identifier");
 auto c=role_contract(role);
 auto check=[&](const char* name,double value,double contract,double actual){
  if(!std::isfinite(value))throw std::invalid_argument(std::string("non-finite joint request: ")+name);
  if(std::abs(value)>std::min(contract,actual)+1e-9)
   throw std::invalid_argument(std::string("joint request exceeds ")+name+" contract for role "+role);
 };
 check("torso_pitch",req.torso_pitch,c.torso_pitch_limit,kRigTorsoPitchLimit);
 check("head_yaw",req.head_yaw,c.head_yaw_limit,channel_info(PoseChannel::HeadYaw).maximum);
 check("head_pitch",req.head_pitch,c.head_pitch_limit,channel_info(PoseChannel::HeadPitch).maximum);
 check("head_roll",req.head_roll,c.head_roll_limit,channel_info(PoseChannel::HeadRoll).maximum);
 std::string hand=req.hand.empty()?c.primary_hand:req.hand;
 if(hand!="left_hand"&&hand!="right_hand")throw std::invalid_argument("unsupported hand attachment: "+hand);
 if(req.expression&&!c.expressions)throw std::invalid_argument("role does not support expression channels");
}
// Apply the role contract to a compiled pose. Head channels and upright torso
// pitch are clamped to both the role and rig limits; downed/fall/recover torso
// poses are intentionally preserved, and expressions are zeroed if disallowed.
inline PoseChannels apply_role_contract_pose(PoseChannels p,const std::string& role,bool downed){
 if(!valid_identifier(role))throw std::invalid_argument("invalid role identifier");
 if(!pose_finite(p))throw std::invalid_argument("non-finite pose for role "+role);
 auto c=role_contract(role);
 auto clamp_channel_to=[&](PoseChannel ch,double limit){
  double bound=std::min(limit,channel_info(ch).maximum);
  p[ch]=std::clamp(p[ch],-bound,bound);
 };
 clamp_channel_to(PoseChannel::HeadYaw,c.head_yaw_limit);
 clamp_channel_to(PoseChannel::HeadPitch,c.head_pitch_limit);
 clamp_channel_to(PoseChannel::HeadRoll,c.head_roll_limit);
 if(!downed){
  double torso=std::min(c.torso_pitch_limit,kRigTorsoPitchLimit);
  p[PoseChannel::TorsoPitch]=std::clamp(p[PoseChannel::TorsoPitch],-torso,torso);
 }
 if(!c.expressions){
  for(auto ch:{PoseChannel::Happy,PoseChannel::Worried,PoseChannel::Angry,PoseChannel::Surprised,PoseChannel::Sad})p[ch]=0.0;
 }
 return p;
}
inline bool is_safe_local_asset_path(std::string_view path){
 if(path.empty()||path.size()>240||path.front()=='/'||path.back()=='/')return false;
 for(unsigned char c:path){
  if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'||c=='/'))return false;
 }
 if(path.find("//")!=std::string_view::npos)return false;
 size_t start=0;
 while(start<=path.size()){
  size_t slash=path.find('/',start);
  auto segment=path.substr(start,slash==std::string_view::npos?std::string_view::npos:slash-start);
  if(segment.empty()||segment=="."||segment=="..")return false;
  if(slash==std::string_view::npos)break;
  start=slash+1;
 }
 return true;
}
inline bool valid_sha256_hex(std::string_view digest){
 if(digest.size()!=64)return false;
 for(unsigned char c:digest)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F')))return false;
 return true;
}
inline void validate_local_asset_reference(std::string_view path,std::string_view sha256){
 if(!is_safe_local_asset_path(path))throw std::invalid_argument("unsafe local asset reference path");
 if(!valid_sha256_hex(sha256))throw std::invalid_argument("asset reference requires a 64-character SHA-256 digest");
}
inline bool valid_provenance_text(std::string_view text){
 if(text.empty()||text.size()>96||text.front()==' '||text.back()==' ')return false;
 for(unsigned char c:text)if(c<0x20||c>0x7e)return false;
 return true;
}
inline bool path_has_extension(std::string_view path,std::string_view extension){
 if(path.size()<=extension.size())return false;
 auto tail=path.substr(path.size()-extension.size());
 for(std::size_t i=0;i<extension.size();++i){
  unsigned char a=static_cast<unsigned char>(tail[i]),b=static_cast<unsigned char>(extension[i]);
  if(a>='A'&&a<='Z')a=static_cast<unsigned char>(a-'A'+'a');
  if(b>='A'&&b<='Z')b=static_cast<unsigned char>(b-'A'+'a');
  if(a!=b)return false;
 }
 return true;
}
inline void validate_asset_provenance(const AssetProvenance& p,std::string_view kind,std::string_view path){
 if(!valid_identifier(p.import_id))throw std::invalid_argument(std::string("invalid ")+std::string(kind)+" import_id");
 if(p.source_type!="local_path")throw std::invalid_argument(std::string(kind)+" source_type must be local_path; external or network assets are not supported");
 if(!valid_sha256_hex(p.validation_hash))throw std::invalid_argument(std::string(kind)+" requires a 64-character SHA-256 validation_hash");
 if(!valid_provenance_text(p.license))throw std::invalid_argument(std::string(kind)+" requires a bounded non-empty license record");
 if(!valid_provenance_text(p.author))throw std::invalid_argument(std::string(kind)+" requires a bounded non-empty author record");
 if(p.requires_anim_support)throw std::invalid_argument(std::string(kind)+" requires animation support, which is not implemented");
 if(p.version!=1)throw std::invalid_argument(std::string(kind)+" version must be 1");
 validate_local_asset_reference(path,p.validation_hash);
}
inline void validate_texture_reference(const TextureReference& t){
 validate_asset_provenance(t.provenance,"texture",t.path);
 if(!path_has_extension(t.path,".png"))throw std::invalid_argument("texture path must end with .png");
}
inline void validate_mesh_reference(const MeshReference& m,double height){
 validate_asset_provenance(m.provenance,"mesh",m.path);
 if(!path_has_extension(m.path,".obj"))throw std::invalid_argument("mesh path must end with .obj; other mesh formats are not supported");
 if(m.attach!="head"&&m.attach!="torso")throw std::invalid_argument("mesh attach must be head or torso");
 if(!std::isfinite(m.scale)||m.scale<0.05||m.scale>5.0)throw std::invalid_argument("mesh scale must be 0.05-5.0");
 if(!std::isfinite(m.offset.x)||!std::isfinite(m.offset.y)||!std::isfinite(m.offset.z))throw std::invalid_argument("mesh offset must be finite");
 if(std::abs(m.offset.x)>height*0.75||m.offset.y<-height*0.1||m.offset.y>height*1.3||std::abs(m.offset.z)>height*0.75)
  throw std::invalid_argument("mesh offset out of character bounds");
 if(!valid_color(m.color))throw std::invalid_argument("invalid mesh color");
}
inline void validate_character_recipe(const CharacterRecipe& r){
 if(!std::isfinite(r.height)||r.height<0.5||r.height>3.0)throw std::invalid_argument("character height must be 0.5-3.0");
 if(!std::isfinite(r.build)||r.build<0.7||r.build>1.3)throw std::invalid_argument("character build must be 0.7-1.3");
 if(!valid_color(r.skin))throw std::invalid_argument("invalid character skin color");
 if(!valid_color(r.shirt))throw std::invalid_argument("invalid character shirt color");
 if(!valid_color(r.pants))throw std::invalid_argument("invalid character pants color");
 if(!valid_color(r.hair))throw std::invalid_argument("invalid character hair color");
 if(!valid_identifier(r.role))throw std::invalid_argument("character role must be a lowercase identifier");
 if(!supported_voice(r.voice))throw std::invalid_argument("unknown character voice: "+r.voice);
 (void)normalized_accessories(r.accessories);
 if(!r.asset_ref.empty()||!r.asset_sha256.empty()){
  if(r.asset_ref.empty())throw std::invalid_argument("asset digest requires an asset reference");
  throw std::invalid_argument("asset_ref/asset_sha256 are deprecated; use texture or mesh with local_path provenance");
 }
 if(r.texture)validate_texture_reference(*r.texture);
 if(r.mesh)validate_mesh_reference(*r.mesh,r.height);
 if(r.texture&&r.mesh&&r.texture->provenance.import_id==r.mesh->provenance.import_id)
  throw std::invalid_argument("texture and mesh import_id must differ");
}
inline CharacterRecipe normalize_character_recipe(CharacterRecipe r){
 validate_character_recipe(r);
 r.accessories=normalized_accessories(r.accessories);
 return r;
}
inline Color mix_color(Color a,Color b,double t){
 t=std::clamp(t,0.0,1.0);
 return {a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t};
}
inline Color shade_color(Color c,double factor){return {std::clamp(c.r*factor,0.0,1.0),std::clamp(c.g*factor,0.0,1.0),std::clamp(c.b*factor,0.0,1.0)};}
inline bool valid_asset_geometry(const AssetPart& part,double height){
 const auto& c=part.geometry.center;const auto& s=part.geometry.size;
 if(part.role.empty()||part.attach.empty())return false;
 if(!std::isfinite(c.x)||!std::isfinite(c.y)||!std::isfinite(c.z)||!std::isfinite(s.x)||!std::isfinite(s.y)||!std::isfinite(s.z))return false;
 if(!(s.x>0&&s.y>0&&s.z>0))return false;
 if(std::abs(c.x)>height*0.75||c.y<-height*0.1||c.y>height*1.3||std::abs(c.z)>height*0.75)return false;
 if(s.x>height*1.2||s.y>height*1.2||s.z>height*1.2)return false;
 return valid_color(part.color);
}
inline std::vector<AssetPart> character_asset(CharacterRecipe r){
 r=normalize_character_recipe(r);
 auto blocks=humanoid(r.height);
 const char* roles[]={"head","torso","left_arm","right_arm","left_leg","right_leg"};
 const char* attach[]={"head","torso","left_arm","right_arm","left_leg","right_leg"};
 Color colors[]={r.skin,r.shirt,r.shirt,r.shirt,r.pants,r.pants};
 std::vector<AssetPart> out;
 for(size_t i=0;i<blocks.size();++i){
  blocks[i].center.x*=r.build;blocks[i].size.x*=r.build;
  out.push_back({roles[i],blocks[i],colors[i],attach[i]});
 }
 out.push_back({"hair",{{0,r.height*0.98,0},{r.height*0.31*r.build,r.height*0.08,r.height*0.31}},r.hair,"head"});
 const double h=r.height,b=r.build;
 auto add=[&](const std::string& role,Vec3 center,Vec3 size,Color color,const char* attach_to){
  AssetPart part{role,{center,size},color,attach_to};
  if(!valid_asset_geometry(part,h))throw std::invalid_argument("character accessory geometry out of bounds: "+role);
  out.push_back(part);
 };
 for(const auto& accessory:r.accessories){
  if(accessory=="hat"){
   Color crown=mix_color(r.shirt,r.hair,0.35);
   add("hat_brim",{0,h*1.045,0},{h*0.42*b,h*0.035,h*0.42},shade_color(crown,0.72),"head");
   add("hat_crown",{0,h*1.11,0},{h*0.26*b,h*0.10,h*0.26},shade_color(crown,0.95),"head");
  }else if(accessory=="scarf"){
   Color scarf=shade_color(mix_color(r.shirt,{0.92,0.88,0.78},0.25),0.95);
   add("scarf",{0,h*0.70,0},{h*0.36*b,h*0.065,h*0.26},scarf,"torso");
  }else if(accessory=="backpack"){
   Color pack=shade_color(mix_color(r.pants,r.hair,0.5),0.9);
   add("backpack",{0,h*0.56,-h*0.17},{h*0.28*b,h*0.26,h*0.14},pack,"torso");
  }else if(accessory=="shoulder_pads"){
   Color pad=shade_color(mix_color(r.shirt,{0.6,0.6,0.65},0.4),0.85);
   add("shoulder_pad_left",{-h*0.25*b,h*0.725,0},{h*0.19*b,h*0.075,h*0.20},pad,"torso");
   add("shoulder_pad_right",{h*0.25*b,h*0.725,0},{h*0.19*b,h*0.075,h*0.20},pad,"torso");
  }
 }
 for(const auto& part:out)if(!valid_asset_geometry(part,r.height))throw std::invalid_argument("character geometry out of bounds: "+part.role);
 return out;
}
class CharacterRegistry {
 std::map<std::string,CharacterRecipe> recipes_;
public:
 const CharacterRecipe& add(const std::string& id,CharacterRecipe recipe){
  if(!valid_identifier(id))throw std::invalid_argument("invalid character id: "+id);
  if(recipes_.count(id))throw std::invalid_argument("duplicate character id: "+id);
  auto normalized=normalize_character_recipe(std::move(recipe));
  auto [it,inserted]=recipes_.emplace(id,std::move(normalized));
  return it->second;
 }
 bool contains(const std::string& id)const{return recipes_.count(id)!=0;}
 const CharacterRecipe& at(const std::string& id)const{
  auto it=recipes_.find(id);
  if(it==recipes_.end())throw std::out_of_range("unknown character id: "+id);
  return it->second;
 }
 size_t size()const{return recipes_.size();}
 const std::map<std::string,CharacterRecipe>& all()const{return recipes_;}
};
inline std::vector<AssetPart> prop_asset(const std::string& kind,double s,Color color){
 if(!std::isfinite(s)||s<0.1||s>20||!valid_color(color))throw std::invalid_argument("prop recipe");
 std::vector<AssetPart> out;
 auto add=[&](std::string role,Vec3 p,Vec3 d){out.push_back({role,{{p.x*s,p.y*s,p.z*s},{d.x*s,d.y*s,d.z*s}},color});};
 if(kind=="table"||kind=="chair"){
 double h=kind=="table"?0.8:0.45,w=kind=="table"?1.4:0.5;
 add("surface",{0,h,0},{w,0.1,w});
 for(double x:{-1.,1.})for(double z:{-1.,1.})add("leg",{x*w*0.4,h/2,z*w*0.4},{0.08,h,0.08});
 if(kind=="chair")add("back",{0,h+0.25,-w*0.45},{w,0.5,0.08});
 }else if(kind=="house"){
 add("left_wall",{-1,1,0},{0.15,2,2});add("right_wall",{1,1,0},{0.15,2,2});add("back_wall",{0,1,-1},{2,2,0.15});add("roof",{0,2.1,0},{2.3,0.2,2.3});
 }else throw std::invalid_argument("unknown asset");
 return out;
}
}
