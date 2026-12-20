#include "movie_ir.hpp"
#include "capabilities.hpp"
#include "text_director.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace cineforge;
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F f){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error("invalid expression input accepted");}
static bool close(double a,double b,double eps=1e-9){return std::abs(a-b)<=eps;}

int main(){try{
 // Bounded head/gaze/expression channels and explicit expression-name mapping.
 {
  check(close(channel_info(PoseChannel::HeadYaw).maximum,1.1),"head yaw bound");
  check(close(channel_info(PoseChannel::HeadPitch).maximum,0.6),"head pitch bound");
  check(close(channel_info(PoseChannel::HeadRoll).maximum,0.5),"head roll bound");
  check(close(clamp_channel(PoseChannel::HeadYaw,4.0),1.1),"head yaw clamp");
  check(close(clamp_channel(PoseChannel::HeadPitch,-4.0),-0.6),"head pitch clamp");
  check(close(clamp_channel(PoseChannel::HeadRoll,4.0),0.5),"head roll clamp");
  check(close(clamp_channel(PoseChannel::GazeX,-4.0),-1.0)&&close(clamp_channel(PoseChannel::GazeY,4.0),1.0),"gaze clamp");
  check(close(clamp_channel(PoseChannel::Happy,2.0),1.0)&&close(clamp_channel(PoseChannel::Sad,-1.0),0.0),"expression clamp");
  for(auto name:{"happy","worried","angry","surprised","sad"})check(expression_channel(name)!=PoseChannel::Count,"expression name");
  check(expression_channel("neutral")==PoseChannel::Count,"neutral expression name");
  rejects([]{expression_channel("smug");});
  rejects([]{clamp_channel(PoseChannel::Blink,NAN);});
  // Existing layer names remain available for diagnostics.
  check(std::string(pose_layer_name(PoseLayerKind::Look))=="look"&&std::string(pose_layer_name(PoseLayerKind::Expression))=="expression","layer names");
 }

 // Every semantic expression is bounded, fades, holds, resets to neutral and is deterministic.
 {
  for(auto name:{"happy","worried","angry","surprised","sad"}){
   MovieIR m;m.actors={{"a",{0,0,0}}};m.ticks=60;
   m.poses={{"a","expression",10,40,{1,0,0},"",name}};
   auto first=compile_movie(m),second=compile_movie(m);
   auto channel=expression_channel(name);
   check(close(first[10].actors[0].pose[channel],0.0),"expression starts at neutral edge");
   check(first[16].actors[0].pose[channel]>0.99,"expression holds");
   check(first[13].actors[0].pose[channel]>0.3&&first[13].actors[0].pose[channel]<0.7,"expression fade in");
   check(first[39].actors[0].pose[channel]==0.0,"expression fade out");
   check(first[40].actors[0].pose[channel]==0.0&&first[9].actors[0].pose[channel]==0.0,"expression window reset");
   for(size_t t=0;t<first.size();++t){
    auto& a=first[t].actors[0];auto& b=second[t].actors[0];
    check(pose_finite(a.pose)&&a.pose==b.pose,"expression deterministic finite");
    for(auto other:{PoseChannel::Happy,PoseChannel::Worried,PoseChannel::Angry,PoseChannel::Surprised,PoseChannel::Sad}){
     if(other!=channel)check(a.pose[other]==0.0,"single active expression channel");
    }
    check(a.pose[channel]>=0.0&&a.pose[channel]<=1.0,"expression bounded");
   }
   MovieIR half=m;half.poses[0].value={0.5,0,0};
   check(compile_movie(half)[25].actors[0].pose[channel]>0.45&&compile_movie(half)[25].actors[0].pose[channel]<0.55,"expression intensity");
  }
  // Very short expression windows still show bounded weight and reset cleanly.
  {
   MovieIR brief;brief.actors={{"a",{0,0,0}}};brief.ticks=10;
   brief.poses={{"a","expression",4,6,{0.8,0,0},"","angry"}};
   auto frames=compile_movie(brief);
   check(close(frames[4].actors[0].pose[PoseChannel::Angry],0.8)&&close(frames[5].actors[0].pose[PoseChannel::Angry],0.8),"short expression weight");
   check(frames[3].actors[0].pose[PoseChannel::Angry]==0.0&&frames[6].actors[0].pose[PoseChannel::Angry]==0.0,"short expression reset");
  }
  MovieIR m;m.actors={{"a",{0,0,0}}};m.ticks=60;
  m.poses={{"a","expression",5,20,{1,0,0},"","neutral"}};
  {
   auto neutral_pose=compile_movie(m)[10].actors[0].pose;
   for(auto ch:{PoseChannel::Happy,PoseChannel::Worried,PoseChannel::Angry,PoseChannel::Surprised,PoseChannel::Sad})
    check(neutral_pose[ch]==0.0,"neutral expression action");
  }
  m.poses={{"a","expression",5,20,{1,0,0},"","smug"}};rejects([&]{compile_movie(m);});
  m.poses={{"a","expression",5,20,{1.5,0,0},"","happy"}};rejects([&]{compile_movie(m);});
  m.poses={{"a","expression",5,20,{1,0,0},"","happy"},{"a","expression",10,25,{1,0,0},"","sad"}};
  rejects([&]{compile_movie(m);});
 }

 // Gaze resolves target direction into clamped head yaw/pitch and pupil offsets.
 {
  MovieIR m;m.actors={{"a",{0,0,0}},{"b",{1.0,0,0}}};m.ticks=60;
  m.poses={{"a","gaze",10,40,{0,0,0},"b"}};
  auto first=compile_movie(m),second=compile_movie(m);
  // b is at +X of a whose facing yaw is 0 (+Z): yaw delta 1.57 clamps to 1.1.
  auto& mid=first[20].actors[0];
  check(close(mid.pose[PoseChannel::HeadYaw],1.1)&&close(mid.pose[PoseChannel::GazeX],1.0),"gaze yaw clamp towards target");
  check(mid.pose[PoseChannel::HeadPitch]==0.0&&mid.pose[PoseChannel::GazeY]==0.0,"level gaze pitch");
  check(first[9].actors[0].pose[PoseChannel::HeadYaw]==0.0&&first[40].actors[0].pose[PoseChannel::HeadYaw]==0.0,"gaze window reset");
  for(size_t t=0;t<first.size();++t){
   auto& a=first[t].actors[0];auto& b=second[t].actors[0];
   check(pose_finite(a.pose)&&a.pose==b.pose,"gaze deterministic finite");
   check(std::abs(a.pose[PoseChannel::HeadYaw])<=1.1+1e-9&&std::abs(a.pose[PoseChannel::GazeX])<=1.0+1e-9,"gaze bounded");
  }
  // Facing the target reduces head offset; a downed target pitches gaze down.
  MovieIR faced;faced.actors={{"a",{0,0,0}},{"b",{1,0,0},false,false,true}};faced.ticks=60;
  faced.poses={{"a","face",0,1,{1.5707963267948966,0,0}},{"a","gaze",10,40,{0,0,0},"b"}};
  auto downward=compile_movie(faced)[20].actors[0];
  check(std::abs(downward.pose[PoseChannel::HeadYaw])<0.1,"faced gaze head yaw small");
  check(close(downward.pose[PoseChannel::HeadPitch],0.6)&&close(downward.pose[PoseChannel::GazeY],1.0),"downed target gaze pitch clamp");
  // Missing, self and behind targets fail explicitly.
  MovieIR bad=m;bad.poses={{"a","gaze",10,40,{0,0,0},"ghost"}};rejects([&]{compile_movie(bad);});
  bad=m;bad.poses={{"a","gaze",10,40,{0,0,0},"a"}};rejects([&]{compile_movie(bad);});
  MovieIR behind;behind.actors={{"a",{0,0,0}},{"b",{0,0,-1.5}}};behind.ticks=30;
  behind.poses={{"a","gaze",5,20,{0,0,0},"b"}};rejects([&]{compile_movie(behind);});
  MovieIR overlap;overlap.actors={{"a",{0,0,0}},{"b",{1,0,0}},{"c",{0,0,1}}};overlap.ticks=30;
  overlap.poses={{"a","gaze",5,20,{0,0,0},"b"},{"a","gaze",10,25,{0,0,0},"c"}};
  rejects([&]{compile_movie(overlap);});
  MovieIR close;close.actors={{"a",{0,0,0}},{"b",{0.01,0,0}}};close.ticks=30;
  close.poses={{"a","gaze",5,20,{0,0,0},"b"}};rejects([&]{compile_movie(close);});
 }

 // Deterministic per-actor blink timing, bounded envelope and open default.
 {
  MovieIR m;m.actors={{"ada",{0,0,0}},{"zed",{3,0,0}}};m.ticks=240;
  auto first=compile_movie(m),second=compile_movie(m);
  bool ada_blink=false,zed_blink=false,differ=false,closed=false;
  size_t ada_open=0,zed_open=0;
  for(size_t t=0;t<first.size();++t){
   double a=first[t].actors[0].pose[PoseChannel::Blink],b=first[t].actors[1].pose[PoseChannel::Blink];
   check(pose_finite(first[t].actors[0].pose)&&first[t].actors[0].pose==second[t].actors[0].pose,"blink deterministic");
   check(a>=0.0&&a<=1.0&&b>=0.0&&b<=1.0,"blink bounded");
   if(a>0)ada_blink=true;else ada_open++;
   if(b>0)zed_blink=true;else zed_open++;
   if(a!=b)differ=true;
   if(a==1.0)closed=true;
   check(std::abs(a-deterministic_blink("ada",t,30))<1e-12&&std::abs(b-deterministic_blink("zed",t,30))<1e-12,"blink pure function");
  }
  check(ada_blink&&zed_blink&&differ&&closed,"per-actor blink timing");
  check(ada_open>200&&zed_open>200,"eyes open most ticks");
  // A blink closure spans at most four consecutive ticks then returns to open.
  bool found_closure=false;
  for(size_t t=0;t<first.size();++t)if(first[t].actors[0].pose[PoseChannel::Blink]>0){
   found_closure=true;unsigned span=0;
   while(t+span<first.size()&&first[t+span].actors[0].pose[PoseChannel::Blink]>0)++span;
   check(span<=4&&t+span<first.size()&&first[t+span].actors[0].pose[PoseChannel::Blink]==0.0,"blink closure length and reopen");
   break;
  }
  check(found_closure,"blink closure observed");
 }

 // Capability registry and text grammar expand typed expression/gaze actions.
 {
  auto r=default_capabilities();
  auto names=r.names();
  check(std::find(names.begin(),names.end(),"expression")!=names.end()&&std::find(names.begin(),names.end(),"gaze")!=names.end(),"expression capabilities registered");
  MovieIR m;m.actors={{"a",{0,0,0}},{"b",{1,0,0}}};m.ticks=60;
  r.expand({"expression","a",10,40,{1,0,0},"happy"},m);
  r.expand({"gaze","a",10,40,{0,0,0},"b"},m);
  auto frames=compile_movie(m);
  check(frames[25].actors[0].pose[PoseChannel::Happy]>0.9&&close(frames[25].actors[0].pose[PoseChannel::HeadYaw],1.1),"capability expansion pose");

  std::string prompt="A villager named Ada. A zombie named Zed. Ada looks at Zed. Ada looks happy. Ada says \"Hello!\". Next scene. Ada looks worried.";
  auto story=plan_text(prompt,10),again=plan_text(prompt,10);
  check(story_json(story)==story_json(again),"expression planner determinism");
  bool gaze=false,expression=false;
  for(auto& action:story.scenes[0].actions){
   if(action.kind=="gaze"){gaze=true;check(action.target=="zed","gaze action target");}
   if(action.kind=="expression"){expression=true;check(action.target=="happy","expression action target");}
  }
  check(gaze&&expression,"grammar expands gaze and expression");
  check(story_json(story).find("\"kind\":\"expression\"")!=std::string::npos&&story_json(story).find("\"target\":\"happy\"")!=std::string::npos,"expression JSON serialized");
  auto frames0=compile_movie(story.scenes[0].movie);
  check(frames0.size()==static_cast<size_t>(story.scenes[0].movie.ticks+1),"expression frame count");
  bool saw_gaze=false,saw_happy=false;
  for(auto& f:frames0){
   auto& a=f.actors[0];
   if(a.pose[PoseChannel::Happy]>0.5)saw_happy=true;
   if(std::abs(a.pose[PoseChannel::HeadYaw])>0.1)saw_gaze=true;
  }
  check(saw_gaze&&saw_happy,"planner gaze and expression compile");
  auto worried=compile_movie(story.scenes[1].movie);
  bool saw_worried=false;
  for(auto& f:worried)if(f.actors[0].pose[PoseChannel::Worried]>0.5)saw_worried=true;
  check(saw_worried,"second scene worried expression");
  // Downed actors may look/react but still cannot move or gesture.
  auto downed=plan_text("Hero falls. Hero looks worried. Hero recovers. Hero looks happy.",10);
  check(downed.scenes[0].actions.size()>=4,"downed look accepted");
  rejects([&]{plan_text("Hero looks sideways.",8);});
  rejects([&]{plan_text("Hero looks at.",8);});
  rejects([&]{plan_text("Hero looks at Hero.",8);});
  rejects([&]{plan_text("Hero looks happy now.",8);});
  rejects([&]{plan_text("Hero falls. Hero looks at Hero. Hero recovers.",8);});
 }
 std::cout<<"expression tests passed\n";
 return 0;
}catch(const std::exception& e){std::cerr<<"expression tests failed: "<<e.what()<<'\n';return 1;}}
