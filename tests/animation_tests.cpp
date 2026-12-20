#include "animation.hpp"
#include "movie_ir.hpp"
#include "capabilities.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace cineforge;
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F f){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error("invalid animation accepted");}
static bool close(double a,double b,double eps=1e-9){return std::abs(a-b)<=eps;}
static bool same_pose(const PoseChannels& a,const PoseChannels& b){return a.values==b.values;}

int main(){try{
 // Neutral channels, names and bounds are explicit and deterministic.
 PoseChannels neutral;
 for(unsigned i=0;i<kPoseChannelCount;++i){
  auto channel=static_cast<PoseChannel>(i);
  check(neutral.values[i]==0.0,"neutral pose must be zero");
  check(std::string(channel_info(channel).name)!="invalid"&&std::string(channel_info(channel).name)!="invalid","channel metadata");
  check(channel_info(channel).minimum<channel_info(channel).maximum,"channel bounds");
 }
 check(pose_finite(neutral),"neutral finite");

 // Clip boundaries, easing, interpolation, blend weight and reset.
 ChannelClip clip;clip.owner="test";clip.channel=PoseChannel::LeftArmPitch;clip.begin=10;clip.end=20;
 clip.keys={{0,0.0,Easing::Linear},{5,2.0,Easing::Linear},{10,0.0,Easing::Linear}};
 check(clip.sample(9)==0.0&&clip.sample(10)==0.0&&close(clip.sample(15),2.0)&&close(clip.sample(16),1.6)&&close(clip.sample(19),0.4)&&clip.sample(20)==0.0,"clip interpolation/reset");
 clip.keys[0].easing=Easing::SmoothStep;
 check(close(clip.sample(11),2.0*0.2*0.2*(3.0-2.0*0.2)),"smoothstep clip");
 clip.weight=0.5;
 check(close(clip.sample(15),1.0),"clip blend weight");
 check(clip.sample(19)==clip.sample(19),"determinism");
 ChannelClip bad;
 bad.channel=PoseChannel::Yaw;
 rejects([&]{bad.validate();}); // no keys
 bad=clip;bad.begin=20;bad.end=10;rejects([&]{bad.validate();});
 bad=clip;bad.keys={{2,1.0,Easing::Linear}};rejects([&]{bad.validate();});
 bad=clip;bad.keys={{0,0.0,Easing::Linear},{3,1.0,Easing::Linear},{3,2.0,Easing::Linear}};rejects([&]{bad.validate();});
 bad=clip;bad.keys={{0,0.0,Easing::Linear},{11,1.0,Easing::Linear}};rejects([&]{bad.validate();});
 bad=clip;bad.channel=PoseChannel::Blink;bad.keys={{0,2.0,Easing::Linear}};rejects([&]{bad.validate();});
 bad=clip;bad.weight=2;rejects([&]{bad.validate();});
 bad=clip;bad.keys={{0,std::nan(""),Easing::Linear}};rejects([&]{bad.validate();});
 check(apply_easing(Easing::Linear,0.25)==0.25,"easing linear");
 check(close(apply_easing(Easing::EaseIn,0.5),0.25)&&close(apply_easing(Easing::EaseOut,0.5),0.75),"easing in/out");

 // Masked blending.
 PoseChannels a,b;b[PoseChannel::Yaw]=2.0;b[PoseChannel::Gait]=1.0;
 auto blended=blend_pose(a,b,0.25,pose_mask({PoseChannel::Yaw}));
 check(close(blended[PoseChannel::Yaw],0.5)&&blended[PoseChannel::Gait]==0.0,"masked blend");
 rejects([&]{blend_pose(a,b,-0.1);});

 // Layer precedence, compatible additive gesture, ownership conflicts and reset.
 {
  PoseCompositor stack;
  PoseLayer locomotion;locomotion.kind=PoseLayerKind::Locomotion;locomotion.source="walk";
  locomotion.mask=pose_mask({PoseChannel::Gait,PoseChannel::LeftArmPitch});
  locomotion.pose[PoseChannel::Gait]=0.5;locomotion.pose[PoseChannel::LeftArmPitch]=0.4;
  stack.apply(locomotion);
  PoseLayer facing;facing.kind=PoseLayerKind::Facing;facing.source="face";facing.mask=pose_mask({PoseChannel::Yaw});facing.pose[PoseChannel::Yaw]=1.0;
  stack.apply(facing);
  PoseLayer wave;wave.kind=PoseLayerKind::Gesture;wave.source="wave";wave.additive=true;wave.mask=pose_mask({PoseChannel::LeftArmPitch});wave.pose[PoseChannel::LeftArmPitch]=-0.25;
  stack.apply(wave);
  auto p=stack.finish();
  check(close(p[PoseChannel::LeftArmPitch],0.15)&&close(p[PoseChannel::Gait],0.5)&&close(p[PoseChannel::Yaw],1.0),"compatible layer composition");
  // Higher-priority combat overrides even when a lower-priority layer is pushed later.
  PoseLayer combat;combat.kind=PoseLayerKind::Combat;combat.source="strike";combat.mask=pose_mask({PoseChannel::LeftArmPitch,PoseChannel::TorsoPitch});combat.pose[PoseChannel::LeftArmPitch]=2.0;combat.pose[PoseChannel::TorsoPitch]=-0.3;
  stack.apply(combat);
  PoseLayer lateGait;lateGait.kind=PoseLayerKind::Locomotion;lateGait.source="late";lateGait.mask=pose_mask({PoseChannel::LeftArmPitch});lateGait.pose[PoseChannel::LeftArmPitch]=-1.0;
  stack.apply(lateGait);
  p=stack.finish();
  check(close(p[PoseChannel::LeftArmPitch],2.0)&&close(p[PoseChannel::TorsoPitch],-0.3),"precedence combat over locomotion");
  PoseLayer defeat;defeat.kind=PoseLayerKind::Defeat;defeat.source="downed";defeat.mask=pose_mask({PoseChannel::TorsoPitch,PoseChannel::RootY});defeat.pose[PoseChannel::TorsoPitch]=1.2;defeat.pose[PoseChannel::RootY]=-0.4;
  stack.apply(defeat);
  p=stack.finish();
  check(close(p[PoseChannel::TorsoPitch],1.2)&&close(p[PoseChannel::RootY],-0.4),"defeat precedence");
  PoseLayer again;again.kind=PoseLayerKind::Locomotion;again.source="walk2";again.mask=pose_mask({PoseChannel::Yaw});again.pose[PoseChannel::Yaw]=0.2;
  rejects([&]{PoseCompositor badStack;badStack.apply(again);badStack.apply(again);});
  PoseLayer odd;odd.kind=PoseLayerKind::Gesture;odd.source="";odd.mask=1;odd.pose[PoseChannel::RootX]=0.1;
  rejects([&]{PoseCompositor badStack;badStack.apply(odd);});
  PoseLayer nonfinite;nonfinite.kind=PoseLayerKind::Gesture;nonfinite.source="bad";nonfinite.mask=1;nonfinite.pose[PoseChannel::RootX]=NAN;
  rejects([&]{PoseCompositor badStack;badStack.apply(nonfinite);});
  PoseLayer badWeight=again;badWeight.source="w";badWeight.weight=1.5;
  rejects([&]{PoseCompositor badStack;badStack.apply(badWeight);});
  PoseCompositor fresh;
  check(same_pose(fresh.finish(),neutral),"fresh compositor resets all channels");
 }

 // Existing timeline behavior and generic channels are preserved together.
 {
  MovieIR m;m.ticks=40;m.actors={{"a",{0,0,0}},{"b",{3,0,0}}};
  m.moves={{"a",0,30,{2,0,0}}};
  m.poses={{"a","wave",10,20,{0,0,0}}};
  auto first=compile_movie(m),second=compile_movie(m);
  check(first.size()==41&&first[15].actors[0].position.x==1.0,"position sampling");
  check(first[15].actors[0].gait==second[15].actors[0].gait&&first[15].actors[0].wave>0.8,"legacy action samples");
  check(std::abs(first[15].actors[0].yaw-1.57079632679)<1e-6,"movement facing preserved");
  for(size_t t=0;t<first.size();++t){
   auto& x=first[t].actors[0];auto& y=second[t].actors[0];
   check(pose_finite(x.pose),"finite pose samples");
   check(x.gait==y.gait&&x.yaw==y.yaw&&x.wave==y.wave&&x.sword==y.sword&&same_pose(x.pose,y.pose),"deterministic compile");
   check(x.attachment=="none","walk attachment none");
  }
  auto walking=first[5].actors[0];
  check(close(walking.pose[PoseChannel::Gait],walking.gait)&&close(walking.pose[PoseChannel::LeftArmPitch],walking.gait)&&close(walking.pose[PoseChannel::RightArmPitch],-walking.gait),"locomotion channels");
  auto waving=first[15].actors[0];
  check(close(waving.pose[PoseChannel::LeftArmPitch],waving.gait-waving.wave),"gesture layers onto gait");
  check(first[20].actors[0].wave==0.0&&close(first[20].actors[0].pose[PoseChannel::LeftArmPitch],first[20].actors[0].gait),"gesture resets after window");
  check(first[30].actors[0].pose[PoseChannel::Gait]==0.0&&close(first[40].actors[0].pose[PoseChannel::Yaw],1.5707963267948966),"locomotion resets while facing holds");
 }
 // Combat channels, hand attachment and reset coexist with legacy fields.
 {
  MovieIR m;m.actors={{"hero",{-0.6,0,0}},{"zed",{0.6,0,0},false,true}};m.ticks=100;
  auto r=default_capabilities();
  r.expand({"draw_sword","hero",0,20,{0,0,0}},m);
  r.expand({"strike","hero",20,50,{0,0,0},"zed"},m);
  r.expand({"block","hero",50,75,{0,0,0},"zed"},m);
  r.expand({"dodge","hero",75,100,{0,0,0},"zed"},m);
  auto frames=compile_movie(m),again=compile_movie(m);
  check(!frames[9].actors[0].sword&&frames[10].actors[0].sword&&frames[10].actors[0].attachment=="sword","attachment timing");
  check(frames[5].actors[0].draw>0.5&&frames[30].actors[0].swing>0.8&&frames[44].actors[1].reaction>0.5,"combat legacy fields");
  check(frames[30].actors[0].pose[PoseChannel::RightArmPitch]<-1.0,"combat arm channel");
  check(frames[87].actors[0].pose[PoseChannel::RootX]>0.15&&frames[87].actors[0].pose[PoseChannel::TorsoRoll]>0.3,"dodge root/torso channels");
  check(frames[100].actors[0].pose[PoseChannel::RootX]==0.0&&frames[100].actors[1].pose[PoseChannel::TorsoPitch]==0.0,"combat channel reset");
  check(close(frames[30].actors[0].pose[PoseChannel::Yaw],frames[30].actors[0].yaw),"combat facing channel");
  for(size_t t=0;t<frames.size();++t)for(size_t i=0;i<frames[t].actors.size();++i){
   auto& x=frames[t].actors[i];auto& y=again[t].actors[i];
   check(pose_finite(x.pose)&&same_pose(x.pose,y.pose)&&x.sword==y.sword&&x.attachment==y.attachment,"combat deterministic finite pose");
  }
  MovieIR bad=m;bad.moves.push_back({"hero",27,37,{0,0,0}});rejects([&]{compile_movie(bad);});
  bad=m;bad.poses.push_back({"zed","wave",25,35,{0,0,0}});rejects([&]{compile_movie(bad);});
  bad=m;bad.moves.push_back({"hero",0,5,{0,0,0},"teleport"});rejects([&]{compile_movie(bad);});
 }
 std::cout<<"animation tests passed\n";
 return 0;
}catch(const std::exception& e){std::cerr<<"animation tests failed: "<<e.what()<<'\n';return 1;}}
