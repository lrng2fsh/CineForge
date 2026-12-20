#pragma once
#include "core.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <vector>

namespace cineforge {
// Renderer-neutral semantic pose channels. Values are radians or metres unless
// noted; neutral is zero for every channel (blink 0 = eyes open, expression
// weights 0 = neutral). Renderer adapters map these named channels to rig joints.
enum class PoseChannel : unsigned {
 RootX=0, RootY, RootZ, Yaw, Gait,
 TorsoPitch, TorsoRoll, TorsoYaw,
 LeftArmPitch, LeftArmRoll, RightArmPitch, RightArmRoll,
 LeftLegPitch, LeftLegRoll, RightLegPitch, RightLegRoll,
 HeadYaw, HeadPitch, HeadRoll,
 GazeX, GazeY, Blink,
 Happy, Worried, Angry, Surprised, Sad,
 Count
};
inline constexpr unsigned kPoseChannelCount=static_cast<unsigned>(PoseChannel::Count);
using PoseMask=std::uint64_t;
inline constexpr PoseMask pose_bit(PoseChannel c){return PoseMask{1}<<static_cast<unsigned>(c);}
inline PoseMask pose_mask(std::initializer_list<PoseChannel> channels){
 PoseMask out=0;for(auto c:channels)out|=pose_bit(c);return out;
}
struct ChannelInfo {
 const char* name; double minimum, maximum;
};
// Semantic expression names map to bounded facial channels. "neutral" has no
// channel (PoseChannel::Count) and resets all expression weights to zero.
inline PoseChannel expression_channel(const std::string& name){
 if(name=="happy")return PoseChannel::Happy;
 if(name=="worried")return PoseChannel::Worried;
 if(name=="angry")return PoseChannel::Angry;
 if(name=="surprised")return PoseChannel::Surprised;
 if(name=="sad")return PoseChannel::Sad;
 if(name=="neutral")return PoseChannel::Count;
 throw std::invalid_argument("unknown expression: "+name);
}
// Deterministic per-actor idle blink: a short 4-tick closure every 3-4 seconds
// derived from the actor id, independent of compiler/runtime random state.
inline double deterministic_blink(const std::string& actor,unsigned tick,unsigned fps){
 std::uint64_t h=1469598103934665603ull;
 for(unsigned char c:actor){h^=c;h*=1099511628211ull;}
 unsigned period=std::max(4u,fps*3+(static_cast<unsigned>(h%static_cast<std::uint64_t>(fps+1))));
 unsigned phase=static_cast<unsigned>((h>>16)%period);
 unsigned local=(tick+phase)%period;
 if(local>=4)return 0.0;
 static constexpr double envelope[4]={0.35,1.0,1.0,0.35};
 return envelope[local];
}
constexpr ChannelInfo channel_info(PoseChannel c){
 switch(c){
 case PoseChannel::RootX:return {"root_x",-5,5};
 case PoseChannel::RootY:return {"root_y",-5,5};
 case PoseChannel::RootZ:return {"root_z",-5,5};
 case PoseChannel::Yaw:return {"yaw",-6.283185307179586,6.283185307179586};
 case PoseChannel::Gait:return {"gait",-1.5,1.5};
 case PoseChannel::TorsoPitch:return {"torso_pitch",-3.141592653589793,3.141592653589793};
 case PoseChannel::TorsoRoll:return {"torso_roll",-3.141592653589793,3.141592653589793};
 case PoseChannel::TorsoYaw:return {"torso_yaw",-3.141592653589793,3.141592653589793};
 case PoseChannel::LeftArmPitch:return {"left_arm_pitch",-3.141592653589793,3.141592653589793};
 case PoseChannel::LeftArmRoll:return {"left_arm_roll",-3.141592653589793,3.141592653589793};
 case PoseChannel::RightArmPitch:return {"right_arm_pitch",-3.141592653589793,3.141592653589793};
 case PoseChannel::RightArmRoll:return {"right_arm_roll",-3.141592653589793,3.141592653589793};
 case PoseChannel::LeftLegPitch:return {"left_leg_pitch",-3.141592653589793,3.141592653589793};
 case PoseChannel::LeftLegRoll:return {"left_leg_roll",-3.141592653589793,3.141592653589793};
 case PoseChannel::RightLegPitch:return {"right_leg_pitch",-3.141592653589793,3.141592653589793};
 case PoseChannel::RightLegRoll:return {"right_leg_roll",-3.141592653589793,3.141592653589793};
 case PoseChannel::HeadYaw:return {"head_yaw",-1.1,1.1};
 case PoseChannel::HeadPitch:return {"head_pitch",-0.6,0.6};
 case PoseChannel::HeadRoll:return {"head_roll",-0.5,0.5};
 case PoseChannel::GazeX:return {"gaze_x",-1,1};
 case PoseChannel::GazeY:return {"gaze_y",-1,1};
 case PoseChannel::Blink:return {"blink",0,1};
 case PoseChannel::Happy:return {"happy",0,1};
 case PoseChannel::Worried:return {"worried",0,1};
 case PoseChannel::Angry:return {"angry",0,1};
 case PoseChannel::Surprised:return {"surprised",0,1};
 case PoseChannel::Sad:return {"sad",0,1};
 case PoseChannel::Count:break;
 }
 return {"invalid",0,0};
}
inline double clamp_channel(PoseChannel c,double value){
 auto info=channel_info(c);
 if(!std::isfinite(value))throw std::invalid_argument("non-finite pose channel");
 return std::clamp(value,info.minimum,info.maximum);
}
struct PoseChannels {
 std::array<double,kPoseChannelCount> values{};
 double& operator[](PoseChannel c){return values[static_cast<size_t>(c)];}
 double operator[](PoseChannel c)const{return values[static_cast<size_t>(c)];}
 bool operator==(const PoseChannels&)const=default;
};
inline bool pose_finite(const PoseChannels& p){
 for(double v:p.values)if(!std::isfinite(v))return false;
 return true;
}
inline PoseChannels clamp_pose(PoseChannels p){
 for(unsigned i=0;i<kPoseChannelCount;++i)p.values[i]=clamp_channel(static_cast<PoseChannel>(i),p.values[i]);
 return p;
}
inline PoseChannels blend_pose(const PoseChannels& a,const PoseChannels& b,double weight,PoseMask mask=~PoseMask{0}){
 if(!std::isfinite(weight)||weight<0||weight>1)throw std::invalid_argument("pose blend weight");
 PoseChannels out=a;
 for(unsigned i=0;i<kPoseChannelCount;++i)if(mask&(PoseMask{1}<<i))out.values[i]=a.values[i]+(b.values[i]-a.values[i])*weight;
 return out;
}

enum class Easing { Linear, SmoothStep, EaseIn, EaseOut };
inline double apply_easing(Easing easing,double u){
 if(!std::isfinite(u))throw std::invalid_argument("easing input");
 u=std::clamp(u,0.0,1.0);
 switch(easing){
 case Easing::Linear:return u;
 case Easing::SmoothStep:return u*u*(3.0-2.0*u);
 case Easing::EaseIn:return u*u;
 case Easing::EaseOut:return 1.0-(1.0-u)*(1.0-u);
 }
 return u;
}
struct Keyframe {
 unsigned tick=0;
 double value=0;
 Easing easing=Easing::SmoothStep;
};
// A deterministic channel clip active on [begin,end). Outside that window the
// channel returns neutral zero, so poses cannot leak across actions or renders.
struct ChannelClip {
 std::string owner="animation";
 PoseChannel channel=PoseChannel::Yaw;
 unsigned begin=0,end=0;
 std::vector<Keyframe> keys;
 double weight=1;
 void validate()const{
  if(owner.empty()||begin>=end||keys.empty()||keys.size()>10000||!std::isfinite(weight)||weight<0||weight>1)
   throw std::invalid_argument("invalid animation clip bounds");
  auto bounds=channel_info(channel);
  if(keys.front().tick!=0)throw std::invalid_argument("animation clip must start at local tick 0");
  for(size_t i=0;i<keys.size();++i){
   const auto& k=keys[i];
   if(!std::isfinite(k.value)||k.value<bounds.minimum-1e-9||k.value>bounds.maximum+1e-9||k.tick>end-begin)
    throw std::invalid_argument("invalid animation key");
   if(i&&k.tick<=keys[i-1].tick)throw std::invalid_argument("animation keys must be strictly increasing");
  }
 }
 double sample(unsigned tick)const{
  validate();
  if(tick<begin||tick>=end)return 0;
  double local=double(tick-begin);
  if(local<=double(keys.front().tick))return clamp_channel(channel,keys.front().value*weight);
  if(local>=double(keys.back().tick))return clamp_channel(channel,keys.back().value*weight);
  for(size_t i=0;i+1<keys.size();++i){
   if(local<double(keys[i+1].tick)){
    double span=double(keys[i+1].tick-keys[i].tick);
    double u=apply_easing(keys[i].easing,(local-double(keys[i].tick))/span);
    double value=keys[i].value+(keys[i+1].value-keys[i].value)*u;
    return clamp_channel(channel,value*weight);
   }
  }
  return 0;
 }
};

enum class PoseLayerKind : unsigned { Locomotion=1, Facing=2, Speech=3, Gesture=4, Combat=5, Airborne=6, Defeat=7, Look=8, Expression=9 };
inline const char* pose_layer_name(PoseLayerKind kind){
 switch(kind){
 case PoseLayerKind::Locomotion:return "locomotion";
 case PoseLayerKind::Facing:return "facing";
 case PoseLayerKind::Speech:return "speech";
 case PoseLayerKind::Gesture:return "gesture";
 case PoseLayerKind::Combat:return "combat";
 case PoseLayerKind::Airborne:return "airborne";
 case PoseLayerKind::Defeat:return "defeat";
 case PoseLayerKind::Look:return "look";
 case PoseLayerKind::Expression:return "expression";
 }
 return "unknown";
}
struct PoseLayer {
 PoseLayerKind kind=PoseLayerKind::Locomotion;
 PoseMask mask=0;
 PoseChannels pose{};
 double weight=1;
 bool additive=false;
 std::string source="";
};
// Priority order is explicit: Expression > Look > Defeat > Airborne > Combat >
// Gesture > Speech > Facing > Locomotion. Look (head/gaze/blink) and Expression
// own separate head/face channels, so they compose with all body layers. Higher
// priority wins for overrides regardless of push order; same-kind overlapping
// writes are rejected as conflicting ownership.
// Additive layers (e.g. wave on locomotion) blend only onto lower-priority
// channels and reject colliding same-kind owners.
class PoseCompositor {
 PoseChannels result_{};
 std::array<unsigned,kPoseChannelCount> owner_{};
 std::array<unsigned,kPoseChannelCount> additive_owner_{};
 public:
 void apply(const PoseLayer& layer){
  if(layer.source.empty()||!std::isfinite(layer.weight)||layer.weight<0||layer.weight>1||!pose_finite(layer.pose))
   throw std::invalid_argument("invalid pose layer");
  unsigned priority=static_cast<unsigned>(layer.kind);
  for(unsigned i=0;i<kPoseChannelCount;++i){
   if(!(layer.mask&(PoseMask{1}<<i)))continue;
   auto channel=static_cast<PoseChannel>(i);
   double value=layer.pose.values[i]*layer.weight;
   auto info=channel_info(channel);
   if(layer.additive&&(owner_[i]==priority||additive_owner_[i]==priority))
    throw std::invalid_argument(std::string("conflicting additive pose channel: ")+info.name);
   if(!layer.additive&&owner_[i]==priority)
    throw std::invalid_argument(std::string("conflicting pose channel ownership: ")+info.name);
   if(owner_[i]>priority)continue;
   if(layer.additive){
    result_.values[i]+=value;
    additive_owner_[i]=priority;
    if(owner_[i]==0)owner_[i]=priority;
   }else{
    result_.values[i]=value;
    owner_[i]=priority;
    additive_owner_[i]=0;
   }
  }
  for(unsigned i=0;i<kPoseChannelCount;++i)result_.values[i]=clamp_channel(static_cast<PoseChannel>(i),result_.values[i]);
 }
 PoseChannels finish()const{return result_;}
};
}
