#include "text_director.hpp"
#include "story.hpp"
#include <iostream>

using namespace cineforge;
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F f){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error("invalid combat accepted");}
int main(){try{
 MovieIR m;
 m.actors={{"hero",{-0.6,0,0}},{"zed",{0.6,0,0},false,true}};
 m.ticks=100;
 auto r=default_capabilities();
 r.expand({"draw_sword","hero",0,20,{0,0,0}},m);
 r.expand({"strike","hero",20,50,{0,0,0},"zed"},m);
 r.expand({"block","hero",50,75,{0,0,0},"zed"},m);
 r.expand({"dodge","hero",75,100,{0,0,0},"zed"},m);
 auto frames=compile_movie(m);
 check(!frames[9].actors[0].sword&&frames[10].actors[0].sword&&frames.back().actors[0].sword,"sword timing");
 check(frames[5].actors[0].draw>0.5,"draw pose");
 check(frames[30].actors[0].swing>0.8,"windup");
 check(frames[44].actors[1].reaction>0.5,"hit reaction");
 check(frames[62].actors[0].guard>0.95&&frames[62].actors[0].reaction==0,"block");
 check(frames[87].actors[0].dodge>0.95&&frames[87].actors[0].reaction==0,"dodge");
 check(frames[87].actors[1].zombie,"zombie flag");
 check(frames.back().actors[0].dodge==0&&frames.back().actors[1].swing==0,"pose reset");
 check(std::abs(frames[30].actors[0].yaw-1.57079632679)<1e-6,"combat facing");
 auto shots=plan_shots(m,{{25,45,"hero"}});
 check(std::none_of(shots.begin(),shots.end(),[](auto& s){return s.kind!="wide"&&s.begin<100;}),"combat camera");
 auto bad=m;bad.actors[1].start.x=8;rejects([&]{compile_movie(bad);});
 bad=m;bad.combat[1].target="unknown";rejects([&]{compile_movie(bad);});
 bad=m;bad.combat[1].target="hero";rejects([&]{compile_movie(bad);});
 bad=m;bad.combat.push_back({"strike","zed","hero",35,45});rejects([&]{compile_movie(bad);});
 bad=m;bad.moves.push_back({"hero",27,37,{0,0,0}});rejects([&]{compile_movie(bad);});
 bad=m;bad.poses.push_back({"zed","wave",25,35,{0,0,0}});rejects([&]{compile_movie(bad);});
 bad=m;bad.actors[0].sword=true;rejects([&]{compile_movie(bad);});
 auto story=plan_text("A hero meets a zombie. The hero draws a sword. The hero strikes the zombie. The hero blocks the zombie. Next scene. The hero dodges the zombie. The hero says \"Stay back!\".",15);
 check(story.scenes.size()==2,"two scenes");
 check(story.scenes[1].movie.actors[0].sword,"planner equipment persistence");
 check(story.scenes[1].movie.actors[1].zombie,"planner zombie");
 check(story.scenes[0].movie.ticks+story.scenes[1].movie.ticks+2==450,"frame budget");
 check(story_json(story).find("\"target\":\"zombie\"")!=std::string::npos,"target serialized");
 MovieIR first=m;first.combat.resize(1);
 MovieIR second=m;second.combat.clear();
 auto native=compile_story({{"one","forest",first,{},{},{}},{"two","forest",second,{},{},{}}});
 check(native[1].frames[0].actors[0].sword,"native continuity");
 rejects([]{plan_text("Hero strikes Zombie.",5);});
 rejects([]{plan_text("Hero draws a sword. Next scene. Hero draws a sword.",8);});
 // Slice D: authored anticipation/contact/recoil/recovery phase curves, bounded
 // root offsets and reset.
 {
  MovieIR m;m.actors={{"hero",{-0.6,0,0},true},{"zed",{0.6,0,0},false,true}};m.ticks=40;
  m.combat={{"strike","hero","zed",0,30}};
  auto first=compile_movie(m),second=compile_movie(m);
  check(first[6].actors[0].swing>0.5&&first[6].actors[1].reaction==0,"windup anticipation");
  check(first[6].actors[0].pose[PoseChannel::RootZ]<0,"windup weight shift");
  check(std::abs(first[9].actors[0].swing-1.0)<1e-9,"windup hold");
  check(first[15].actors[0].swing<-0.9&&first[15].actors[0].advance>0.1,"contact follow-through and lunge");
  check(first[15].actors[1].reaction>0.8,"contact reaction");
  check(first[18].actors[1].reaction>0.99&&first[18].actors[1].pose[PoseChannel::RootZ]<-0.09,"recoil peak and pushback");
  check(first[30].actors[0].swing==0&&first[30].actors[0].advance==0&&first[30].actors[1].reaction==0,"recovery reset");
  check(first[30].actors[0].pose[PoseChannel::RootZ]==0&&first[30].actors[1].pose[PoseChannel::RootZ]==0,"combat root reset");
  check(std::abs(first[30].actors[0].pose[PoseChannel::Yaw]-first[30].actors[0].yaw)<1e-9,"post-combat facing channel");
  check(std::abs(first[30].actors[0].yaw-1.57079632679)<1e-6&&std::abs(first[30].actors[1].yaw+1.57079632679)<1e-6,"facing persists after exchange");
  for(size_t t=0;t<first.size();++t){
   auto& a=first[t].actors[0];auto& b=first[t].actors[1];
   check(std::abs(a.position.x+0.6)<1e-9&&std::abs(b.position.x-0.6)<1e-9,"ground positions stationary during combat");
   check(pose_finite(a.pose)&&pose_finite(b.pose),"finite combat poses");
   check(a.advance>=-0.031&&a.advance<=0.121,"bounded lunge budget");
   check(a.pose==second[t].actors[0].pose&&b.pose==second[t].actors[1].pose,"deterministic combat curves");
  }
  // At the minimum valid separation the lunge budget collapses to zero.
  MovieIR tight=m;tight.actors[0].start={-0.4,0,0};tight.actors[1].start={0.4,0,0};
  auto tightFrames=compile_movie(tight);
  check(std::abs(tightFrames[15].actors[0].advance)<1e-9&&tightFrames[15].actors[0].pose[PoseChannel::RootZ]==0,"minimum separation suppresses lunge");
 }
 // Defense outcomes stay distinct from landed strikes.
 {
  MovieIR m;m.actors={{"hero",{-0.6,0,0},true},{"zed",{0.6,0,0},false,true}};m.ticks=80;
  m.combat={{"block","hero","zed",0,25},{"dodge","zed","hero",25,50},{"strike","hero","zed",50,75}};
  auto frames=compile_movie(m);
  check(frames[12].actors[0].guard>0.95&&frames[12].actors[0].reaction==0&&frames[12].actors[1].reaction==0,"block defense outcome");
  check(frames[10].actors[1].swing>0.8,"block attacker swings");
  check(frames[37].actors[1].dodge>0.95&&frames[37].actors[1].reaction==0&&frames[37].actors[0].reaction==0,"dodge defense outcome");
  check(std::abs(frames[37].actors[0].swing)>0.9&&frames[37].actors[1].pose[PoseChannel::RootX]>0.15,"dodge attacker swing and lateral offset");
  check(frames[64].actors[1].reaction>0.9&&frames[64].actors[0].swing<-0.9,"strike lands authored reaction");
  check(frames[75].actors[0].swing==0&&frames[75].actors[0].guard==0&&frames[75].actors[1].dodge==0&&frames[75].actors[1].reaction==0,"defense and strike reset at end");
 }
 // Rapid sequential exchanges: contiguous windows, exact boundary resets and
 // deterministic role swaps.
 {
  MovieIR m;m.actors={{"hero",{-0.6,0,0},true},{"zed",{0.6,0,0},false,true}};m.ticks=110;
  m.combat={{"strike","hero","zed",0,24},{"block","hero","zed",24,48},{"dodge","hero","zed",48,72},{"strike","zed","hero",72,96}};
  auto first=compile_movie(m),second=compile_movie(m);
  for(unsigned t:{24u,48u,72u,96u}){
   for(auto& a:first[t].actors){
    check(a.swing==0&&a.guard==0&&a.dodge==0&&a.reaction==0&&a.advance==0,"rapid exchange boundary fields reset");
    check(a.pose[PoseChannel::RootX]==0&&a.pose[PoseChannel::RootZ]==0&&a.pose[PoseChannel::TorsoPitch]==0,"rapid exchange boundary channels reset");
   }
  }
  check(first[8].actors[0].swing>0.9&&first[12].actors[0].swing<-0.9&&first[12].actors[0].advance>0.05,"first rapid windup and contact");
  check(std::abs(first[36].actors[1].swing)>0.9&&first[36].actors[0].guard>0.95,"second rapid exchange role swap");
  check(std::abs(first[60].actors[1].swing)>0.9&&first[60].actors[0].dodge>0.95,"third rapid exchange role swap");
  check(std::abs(first[84].actors[1].swing)>0.9&&first[84].actors[0].reaction>0.8,"fourth rapid strike");
  for(size_t t=0;t<first.size();++t){
   check(std::abs(first[t].actors[0].yaw-1.57079632679)<1e-6&&std::abs(first[t].actors[1].yaw+1.57079632679)<1e-6,"rapid facing coordinated");
   for(size_t i=0;i<2;++i){
    check(first[t].actors[i].pose==second[t].actors[i].pose,"rapid deterministic poses");
    check(std::abs(first[t].actors[i].position.x-(i?0.6:-0.6))<1e-9,"rapid ground stationary");
   }
  }
  auto shots=plan_shots(m,{{10,40,"hero"}});
  unsigned covered=0;
  for(auto& shot:shots){
   check(shot.begin==covered&&shot.begin<shot.end,"shot coverage contiguous");
   covered=shot.end;
   for(auto& c:m.combat)if(shot.begin<c.end&&c.begin<shot.end)check(shot.kind=="wide","combat camera wide during rapid exchange");
  }
  check(covered==111,"shot coverage reaches end");
  check(std::abs(first[36].target.x)<1e-9&&first[36].camera.z>=4.0,"combat framing midpoint and margin");
 }
 // Actors may move before and after combat; combat uses the moved positions.
 {
  MovieIR m;m.ticks=80;m.actors={{"a",{0,0,0},true},{"b",{2.5,0,0}}};
  m.moves={{"a",0,15,{1.3,0,0}},{"a",50,70,{0.5,0,0}},{"b",50,70,{4.0,0,0}}};
  m.combat={{"strike","a","b",20,44}};
  auto frames=compile_movie(m);
  check(std::abs(frames[15].actors[0].position.x-1.3)<1e-9,"move before combat");
  check(std::abs(frames[20].actors[0].yaw-1.57079632679)<1e-6&&std::abs(frames[20].actors[1].yaw+1.57079632679)<1e-6,"combat facing after move");
  check(std::abs(frames[32].actors[0].position.x-1.3)<1e-9&&std::abs(frames[32].actors[1].position.x-2.5)<1e-9,"stationary ground during exchange");
  check(frames[32].actors[0].swing<-0.9&&frames[32].actors[1].reaction>0.8,"combat on moved positions");
  check(frames[32].actors[0].advance>0.05&&frames[32].actors[0].pose[PoseChannel::RootZ]>0.05,"visual lunge does not move ground root");
  check(std::abs(frames[49].actors[0].yaw-1.57079632679)<1e-6,"facing held until next movement");
  check(std::abs(frames[50].actors[0].yaw+1.57079632679)<1e-6,"movement after combat takes facing");
  check(std::abs(frames[70].actors[0].position.x-0.5)<1e-9&&std::abs(frames[70].actors[1].position.x-4.0)<1e-9,"move after combat endpoint");
  check(frames[70].actors[0].swing==0&&frames[70].actors[0].advance==0&&frames[70].actors[1].reaction==0,"combat state reset after move");
  MovieIR outOfRange=m;outOfRange.moves={{m.moves[0].actor,0,15,{1.9,0,0}}};
  outOfRange.combat={{"strike","a","b",20,44}};
  rejects([&]{compile_movie(outOfRange);});
 }
 // Cross-scene state reset keeps equipment/positions but clears active combat
 // animation, and a second scene cannot redraw an equipped sword.
 {
  MovieIR first;first.ticks=60;first.actors={{"hero",{-0.6,0,0}},{"zed",{0.6,0,0},false,true}};
  first.combat={{"draw_sword","hero","",0,12},{"strike","hero","zed",12,48}};
  MovieIR second;second.ticks=30;second.actors={{"hero",{0,0,0}},{"zed",{0,0,0},false,true}};
  auto clips=compile_story({{"one","forest",first,{},{},{}},{"two","forest",second,{},{},{}}});
  auto& start=clips[1].frames.front();
  check(start.actors[0].sword&&start.actors[0].attachment=="sword","cross-scene equipment continuity");
  check(start.actors[0].swing==0&&start.actors[0].advance==0&&start.actors[1].reaction==0,"cross-scene combat state reset");
  check(start.actors[0].pose[PoseChannel::RootX]==0&&start.actors[0].pose[PoseChannel::RootZ]==0,"cross-scene root reset");
  check(std::abs(start.actors[0].position.x+0.6)<1e-9&&std::abs(start.actors[1].position.x-0.6)<1e-9,"cross-scene position continuity");
  MovieIR redraw=second;redraw.combat={{"draw_sword","hero","",0,12}};
  rejects([&]{compile_story({{"one","forest",first,{},{},{}},{"two","forest",redraw,{},{},{}}});});
 }
 // Explicit defense/defeat outcomes from the text planner.
 {
  auto story=plan_text("A hero meets a zombie. The hero draws a sword. The hero strikes the zombie. The zombie blocks the hero. The zombie dodges the hero. The hero strikes the zombie. The zombie falls. The zombie recovers.",12);
  check(story.scenes.size()==1,"defeat story scene count");
  auto& movie=story.scenes[0].movie;
  validate(movie);
  auto frames=compile_movie(movie);
  const CombatIR* strike=nullptr;const CombatIR* block=nullptr;const CombatIR* dodge=nullptr;const AirIR* fall=nullptr;const AirIR* recover=nullptr;
  for(auto& c:movie.combat){
   if(c.kind=="strike"&&!strike)strike=&c;
   if(c.kind=="block"&&!block)block=&c;
   if(c.kind=="dodge"&&!dodge)dodge=&c;
  }
  for(auto& a:movie.air){
   if(a.kind=="fall")fall=&a;
   if(a.kind=="recover")recover=&a;
  }
  check(strike&&block&&dodge&&fall&&recover,"planner emits combat and defeat actions");
  check(frames[strike->begin+(strike->end-strike->begin)*3/5].actors[1].reaction>0.8,"planned strike lands");
  for(unsigned t=block->begin;t<block->end;++t)check(frames[t].actors[1].reaction==0,"planned block prevents recoil");
  check(frames[(block->begin+block->end)/2].actors[1].guard>0.95,"planned block guard");
  for(unsigned t=dodge->begin;t<dodge->end;++t)check(frames[t].actors[1].reaction==0,"planned dodge prevents recoil");
  check(frames[(dodge->begin+dodge->end)/2].actors[1].dodge>0.95,"planned dodge offset");
  check(frames[fall->begin].actors[1].downed&&frames[fall->end].actors[1].downed&&frames[fall->end].actors[1].pose[PoseChannel::TorsoPitch]>1.3,"planned fall defeat hold");
  check(frames[recover->begin].actors[1].downed&&!frames[recover->end].actors[1].downed,"planned recovery restores standing");
  check(frames.back().actors[1].pose[PoseChannel::TorsoPitch]==0.0,"planned recovery resets pose");
  rejects([]{plan_text("A hero named H. A zombie named Z. H falls. H strikes Z. H recovers.",8);});
 }
 std::cout<<"combat tests passed\n";
 return 0;
}catch(const std::exception& e){std::cerr<<"combat tests failed: "<<e.what()<<'\n';return 1;}}
