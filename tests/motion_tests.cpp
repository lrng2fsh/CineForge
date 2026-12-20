#include "movie_ir.hpp"
#include "capabilities.hpp"
#include "text_director.hpp"
#include "story.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

using namespace cineforge;
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F f){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error("invalid motion accepted");}
static bool close(double a,double b,double eps=1e-9){return std::abs(a-b)<=eps;}
static bool neutral_except_blink(const PoseChannels& p){for(unsigned i=0;i<kPoseChannelCount;++i){if(static_cast<PoseChannel>(i)==PoseChannel::Blink)continue;if(p.values[i]!=0.0)return false;}return true;}

int main(){try{
 // Capability registry exposes the new typed motion verbs.
 {
  auto r=default_capabilities();
  for(auto name:{"run","jump","fall","recover"}){
   MovieIR m;m.actors={{"a",{0,0,0}}};m.ticks=60;
   ActionIR action{name,"a",10,40,{0,0,0}};
   if(std::string(name)=="run")action.destination={3,0,0};
   r.expand(action,m);
  }
 }
 // Running: faster gait/arms/torso, bounded speed, exact endpoint, reset.
 {
  MovieIR m;m.actors={{"a",{0,0,0}}};m.ticks=30;m.moves={{"a",0,30,{4.5,0,0},"run"}};
  auto first=compile_movie(m),second=compile_movie(m);
  check(first.size()==31&&close(first[15].actors[0].position.x,2.25)&&close(first[30].actors[0].position.x,4.5),"run endpoints");
  bool saw_running=false;
  for(size_t t=0;t<first.size();++t){
   auto& a=first[t].actors[0];auto& b=second[t].actors[0];
   check(pose_finite(a.pose)&&a.pose==b.pose&&a.gait==b.gait&&a.running==b.running,"run deterministic finite");
   if(a.running){saw_running=true;check(a.position.y==0.0&&close(a.pose[PoseChannel::Yaw],1.5707963267948966,1e-6),"run facing/ground");}
  }
  check(saw_running,"run flag active");
  auto peak=std::max_element(first.begin(),first.end(),[](auto& a,auto& b){return std::abs(a.actors[0].gait)<std::abs(b.actors[0].gait);});
  check(std::abs(peak->actors[0].gait)>0.7,"run gait amplitude");
  auto pose_peak=first[peak-first.begin()].actors[0].pose;
  check(pose_peak[PoseChannel::TorsoPitch]>0.1,"run torso lean");
  check(first[30].actors[0].pose[PoseChannel::Gait]==0.0&&first[30].actors[0].pose[PoseChannel::LeftArmPitch]==0.0&&first[30].actors[0].pose[PoseChannel::TorsoPitch]==0.0,"run pose reset (facing holds)");
  // Speed bounds relative to duration and style.
  MovieIR slow=m;slow.moves={{"a",0,30,{4.5,0,0},"walk"}};rejects([&]{compile_movie(slow);});
  slow.moves={{"a",0,30,{8,0,0},"run"}};rejects([&]{compile_movie(slow);});
  // Grounded moves may not change height; actors may not overlap.
  slow.moves={{"a",0,30,{2,1,0},"walk"}};rejects([&]{compile_movie(slow);});
  MovieIR overlap;overlap.ticks=30;overlap.actors={{"a",{0,0,0}},{"b",{2,0,0}}};
  overlap.moves={{"a",0,30,{2,0,0}}};rejects([&]{compile_movie(overlap);});
  MovieIR same;same.ticks=10;same.actors={{"a",{0,0,0}},{"b",{0,0,0}}};rejects([&]{compile_movie(same);});
 }
 // Jump: explicit root-Y arc from ground to ground with apex, settle and reset.
 {
  MovieIR m;m.actors={{"a",{0,0,0}}};m.ticks=60;m.air={{"a","jump",10,40}};
  auto first=compile_movie(m),second=compile_movie(m);
  double apex=0;
  for(size_t t=0;t<first.size();++t){
   auto a=first[t].actors[0];auto b=second[t].actors[0];
   check(pose_finite(a.pose)&&a.pose==b.pose&&a.position.x==b.position.x&&a.position.y==b.position.y&&a.position.z==b.position.z&&a.jumping==b.jumping,"jump deterministic finite");
   check(close(a.position.y,0.0)&&close(a.position.x,0.0)&&close(a.position.z,0.0),"jump grounded position");
   check(a.pose[PoseChannel::RootY]>=-1e-9&&a.pose[PoseChannel::RootY]<=1.0+1e-9,"jump root bounded");
   apex=std::max(apex,a.pose[PoseChannel::RootY]);
  }
  check(close(first[10].actors[0].pose[PoseChannel::RootY],0.0)&&close(first[40].actors[0].pose[PoseChannel::RootY],0.0),"jump endpoints on ground");
  check(apex>0.9,"jump apex");
  check(first[23].actors[0].jumping&&first[39].actors[0].downed==false,"jump flag");
  check(neutral_except_blink(first[40].actors[0].pose)&&!first[40].actors[0].jumping,"jump landing reset");
  // Impossible durations and conflicting actions fail clearly.
  MovieIR bad=m;bad.air={{"a","jump",10,15}};rejects([&]{compile_movie(bad);});
  bad=m;bad.air={{"a","jump",0,61}};rejects([&]{compile_movie(bad);});
  bad=m;bad.moves={{"a",5,20,{1,0,0}}};rejects([&]{compile_movie(bad);});
  bad=m;bad.poses={{"a","wave",5,20,{0,0,0}}};rejects([&]{compile_movie(bad);});
  bad=m;bad.actors.push_back({"b",{1.0,0,0}});
  bad.moves.clear();bad.poses.clear();
  bad.combat={{"strike","a","b",20,35}};rejects([&]{compile_movie(bad);});
  bad=m;bad.air={{"a","jump",10,30},{"a","jump",20,40}};rejects([&]{compile_movie(bad);});
 }
 // Fall/downed and explicit recovery state machine.
 {
  MovieIR m;m.actors={{"a",{0,0,0}}};m.ticks=80;m.air={{"a","fall",10,30},{"a","recover",50,70}};
  auto first=compile_movie(m),second=compile_movie(m);
  check(!first[9].actors[0].downed&&first[10].actors[0].downed,"fall downed start");
  check(first[19].actors[0].downed&&first[40].actors[0].downed&&first[60].actors[0].downed,"downed persists");
  check(first[39].actors[0].pose[PoseChannel::TorsoPitch]>1.3,"downed pose hold");
  check(first[60].actors[0].pose[PoseChannel::TorsoPitch]>0.1&&first[60].actors[0].pose[PoseChannel::TorsoPitch]<1.2,"recover interpolation");
  check(!first[70].actors[0].downed&&neutral_except_blink(first[70].actors[0].pose),"recovered neutral reset");
  check(close(first[80].actors[0].pose[PoseChannel::RootY],0.0)&&!first[80].actors[0].downed,"recovered stays up");
  for(size_t t=0;t<first.size();++t){
   auto a=first[t].actors[0];auto b=second[t].actors[0];
   check(pose_finite(a.pose)&&a.pose==b.pose&&a.downed==b.downed&&a.position.x==0.0,"fall deterministic, no drift");
  }
  // No active movement/gesture/combat/air while downed.
  MovieIR bad=m;bad.moves={{"a",35,45,{0.5,0,0}}};rejects([&]{compile_movie(bad);});
  bad=m;bad.poses={{"a","wave",35,45,{0,0,0}}};rejects([&]{compile_movie(bad);});
  bad=m;bad.actors.push_back({"b",{1.0,0,0}});bad.combat={{"strike","b","a",55,65}};rejects([&]{compile_movie(bad);});
  bad=m;bad.air={{"a","fall",10,30},{"a","recover",50,70},{"a","jump",55,75}};rejects([&]{compile_movie(bad);});
  bad=m;bad.air={{"a","fall",10,30},{"a","recover",20,40}};rejects([&]{compile_movie(bad);});
  bad=m;bad.air={{"a","fall",10,30},{"a","fall",40,60}};rejects([&]{compile_movie(bad);});
  bad=m;bad.air={{"a","recover",10,30}};rejects([&]{compile_movie(bad);});
  // Initial downed state requires explicit recovery before actions.
  MovieIR initial;initial.actors={{"a",{0,0,0},false,false,true}};initial.ticks=50;
  auto frames=compile_movie(initial);
  check(frames[0].actors[0].downed&&frames[0].actors[0].pose[PoseChannel::TorsoPitch]>1.3,"initial downed pose");
  initial.moves={{"a",10,20,{1,0,0}}};rejects([&]{compile_movie(initial);});
  initial.moves.clear();initial.air={{"a","recover",10,30}};
  auto recovered=compile_movie(initial);
  check(!recovered[30].actors[0].downed&&neutral_except_blink(recovered[30].actors[0].pose),"initial downed recovery");
 }
 // Obstacle routing preserves the run style and bounded navigation path.
 {
  Navigator nav({{{2,0,0},1.0}},10,0.5);
  MovieIR m;m.ticks=120;m.actors={{"a",{0,0,0}}};m.moves={{"a",10,110,{4,0,0},"run"}};
  auto routed=route_movie(m,nav);
  check(routed.moves.size()>2,"run route detours obstacle");
  for(auto& move:routed.moves)check(move.style=="run","route preserves run style");
  auto frames=compile_movie(routed);
  bool running=false;
  for(size_t t=1;t<frames.size();++t){
   check(nav.clear(frames[t-1].actors[0].position,frames[t].actors[0].position),"route clears obstacle");
   if(frames[t].actors[0].running)running=true;
  }
  check(running&&close(frames.back().actors[0].position.x,4.0)&&close(frames.back().actors[0].position.z,0.0),"route endpoint");
 }
 // Text grammar, downed ordering, deterministic JSON and continuity across scene cuts.
 {
  std::string prompt="Hero runs left. Hero jumps. Hero falls. Hero recovers. Hero waves.";
  auto a=plan_text(prompt,10),b=plan_text(prompt,10);
  check(story_json(a)==story_json(b),"motion planner determinism");
  auto& scene=a.scenes[0];
  validate(scene.movie);
  bool run=false,jump=false,fall=false,recover=false;
  for(auto& action:scene.actions){
   if(action.kind=="run"){run=true;check(action.destination.x==-2.0,"run distance");}
   if(action.kind=="jump")jump=true;
   if(action.kind=="fall")fall=true;
   if(action.kind=="recover")recover=true;
  }
  check(run&&jump&&fall&&recover,"grammar actions expanded");
  auto frames=compile_movie(scene.movie),second=compile_movie(scene.movie);
  check(frames.size()==static_cast<size_t>(scene.movie.ticks+1),"motion frame count");
  check(frames[30].actors[0].running,"planner run style");
  check(frames[150].actors[0].downed&&frames[150].actors[0].pose[PoseChannel::TorsoPitch]>1.3,"planner fall hold");
  check(close(frames[210].actors[0].position.x,-2.0)&&!frames[210].actors[0].downed,"planner recovered position");
  check(frames[250].actors[0].pose[PoseChannel::Gait]==0.0&&pose_finite(frames[250].actors[0].pose),"planner wave pose");
  check(compile_movie(scene.movie).back().actors[0].pose==second.back().actors[0].pose,"planner compile determinism");
  rejects([&]{plan_text("Hero falls. Hero waves. Hero recovers.",8);});
  rejects([&]{plan_text("Hero falls. Hero runs left. Hero recovers.",8);});
  rejects([&]{plan_text("Hero falls. Hero jumps. Hero recovers.",8);});
  rejects([&]{plan_text("Hero falls. Hero recovers. Hero recovers.",8);});
  rejects([&]{plan_text("Hero recovers.",8);});
  rejects([&]{plan_text("Hero runs up.",8);});
  rejects([&]{plan_text("Hero jumps ahead.",8);});
  auto cut=plan_text("Hero falls. Next scene. Hero recovers.",8);
  check(cut.scenes.size()==2&&cut.scenes[0].movie.actors[0].downed==false,"falling scene starts standing");
  check(cut.scenes[1].movie.actors[0].downed,"downed state persists at scene cut");
  check(story_json(cut).find("\"downed\":true")!=std::string::npos,"downed serialized");
  std::vector<StoryScene> scenes;
  for(auto& s:cut.scenes)scenes.push_back({"scene-"+std::to_string(scenes.size()+1),s.location,s.movie});
  auto story=compile_story(scenes);
  check(story[0].frames.back().actors[0].downed,"compiled falling clip ends downed");
  check(story[1].frames.front().actors[0].downed,"compiled next clip starts downed");
  check(!story[1].frames.back().actors[0].downed,"compiled recovery clip ends standing");
 }
 std::cout<<"motion tests passed\n";
 return 0;
}catch(const std::exception& e){std::cerr<<"motion tests failed: "<<e.what()<<'\n';return 1;}}
