#include "story.hpp"
#include <iostream>
#include <stdexcept>
using namespace cineforge;
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F f,const char* message="invalid story accepted"){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error(message);}
int main(){
 try{
  constexpr double pi=3.141592653589793;
  auto close=[](double a,double b){return std::abs(a-b)<1e-6;};
  // Same-location actor, facing and dropped-object continuity.
  StoryScene a;a.id="arrival";a.location="park";a.movie.ticks=30;a.movie.actors={{"hero",{0,0,0},true}};a.movie.moves={{"hero",0,30,{2,0,0}}};a.objects={{"parcel",{0,0,0}}};a.events={{0,"pickup","parcel","hero",""},{30,"drop","parcel","hero",""}};
  StoryScene b=a;b.id="departure";b.movie.moves.clear();b.movie.actors[0].start={9,0,0};b.movie.actors[0].sword=false;b.events.clear();
  StoryScene c=b;c.id="home";c.location="house";c.objects.clear();c.movie.actors[0].start={0,0,0};c.movie.actors[0].sword=false;
  auto clips=compile_story({a,b,c});
  check(clips.size()==3,"scene count");
  check(close(clips[0].frames.back().actors[0].yaw,pi/2),"move facing");
  check(close(clips[1].frames.front().actors[0].position.x,2),"actor position continuity");
  check(close(clips[1].frames.front().actors[0].yaw,pi/2),"actor facing continuity");
  check(clips[1].frames.front().actors[0].sword,"sword continuity");
  check(clips[1].objects.front()[0].owner.empty()&&close(clips[1].objects.front()[0].position.x,2),"dropped object position continuity");
  check(close(clips[2].frames.front().actors[0].position.x,0),"new location explicit start");
  check(clips[2].frames.front().actors[0].sword,"equipment persists across locations");

  // Revisiting a location restores its last actor position and orientation.
  StoryScene p1;p1.id="p1";p1.location="park";p1.movie.ticks=30;p1.movie.actors={{"hero",{0,0,0}}};p1.movie.moves={{"hero",0,30,{2,0,0}}};
  StoryScene h1;h1.id="h1";h1.location="house";h1.movie.ticks=30;h1.movie.actors={{"hero",{0,0,0}}};h1.movie.moves={{"hero",0,30,{1,0,0}}};
  StoryScene p2;p2.id="p2";p2.location="park";p2.movie.ticks=30;p2.movie.actors={{"hero",{0,0,0}}};
  p2.movie.poses.push_back({"hero","wave",0,30,{0,0,0}});
  auto revisit=compile_story({p1,h1,p2});
  check(close(revisit[2].frames.front().actors[0].position.x,2),"revisit actor position");
  check(close(revisit[2].frames.front().actors[0].yaw,pi/2),"revisit actor facing");

  // Explicit facing at tick zero is preserved over inherited orientation.
  StoryScene explicitFacing=p2;explicitFacing.id="p3";explicitFacing.movie.poses.push_back({"hero","face",0,1,{0.25,0,0}});
  auto explicitClips=compile_story({p1,h1,explicitFacing});
  check(close(explicitClips[2].frames.front().actors[0].yaw,0.25),"explicit initial facing");

  // Ownership transfers persist across scenes and location changes.
  StoryScene o1;o1.id="o1";o1.location="park";o1.movie.ticks=30;o1.movie.actors={{"hero",{0,0,0}},{"friend",{0.8,0,0}}};o1.objects={{"box",{0.15,0,0}}};
  o1.events={{0,"pickup","box","hero",""},{10,"exchange","box","hero","friend"}};
  StoryScene o2;o2.id="o2";o2.location="house";o2.movie.ticks=30;o2.movie.actors={{"hero",{0,0,0}},{"friend",{0.8,0,0}}};o2.objects={{"box",{0,0,0}}};
  auto carried=compile_story({o1,o2});
  check(carried[0].objects.back()[0].owner=="friend","ownership transfer");
  check(carried[1].objects.front()[0].owner=="friend","ownership persists across locations");
  StoryScene o3=o2;o3.id="o3";o3.location="park";
  rejects([&]{o3.objects[0].owner="hero";compile_story({o1,o3});},"implicit ownership transfer accepted");
  StoryScene o4=o2;o4.id="o4";o4.movie.actors={{"hero",{0,0,0}}};
  rejects([&]{compile_story({o1,o4});},"owned object with absent owner accepted");

  // An actor may leave the cast and later re-enter at the same location with state intact.
  StoryScene f1;f1.id="f1";f1.location="park";f1.movie.ticks=30;f1.movie.actors={{"hero",{0,0,0},true}};f1.movie.air={{"hero","fall",0,24}};
  StoryScene f2;f2.id="f2";f2.location="house";f2.movie.ticks=30;f2.movie.actors={{"friend",{0,0,0}}};
  StoryScene f3;f3.id="f3";f3.location="park";f3.movie.ticks=30;f3.movie.actors={{"hero",{5,0,0}}};
  auto cast=compile_story({f1,f2,f3});
  check(cast[2].frames.front().actors[0].downed&&cast[2].frames.front().actors[0].sword,"absent actor state persisted");
  check(close(cast[2].frames.front().actors[0].position.x,0),"re-entering actor restored location state");

  // Dropped object persists across an absence and is restored on revisit.
  StoryScene d1;d1.id="d1";d1.location="park";d1.movie.ticks=30;d1.movie.actors={{"hero",{0,0,0}}};d1.movie.moves={{"hero",0,30,{2,0,0}}};d1.objects={{"box",{0,0,0}}};d1.events={{0,"pickup","box","hero",""},{30,"drop","box","hero",""}};
  StoryScene d2;d2.id="d2";d2.location="house";d2.movie.ticks=30;d2.movie.actors={{"friend",{0,0,0}}};
  StoryScene d3;d3.id="d3";d3.location="park";d3.movie.ticks=30;d3.movie.actors={{"hero",{0,0,0}}};d3.objects={{"box",{9,0,0}}};
  auto dropped=compile_story({d1,d2,d3});
  check(close(dropped[2].objects.front()[0].position.x,2),"dropped object revisit state");
  StoryScene d4=d3;d4.id="d4";d4.location="house";d4.movie.actors={{"friend",{0,0,0}}};
  rejects([&]{compile_story({d1,d2,d4});},"unowned object moved locations");

  // Actor IDs stay stable across scene cuts even when an unrelated actor is inserted first.
  StoryScene r1;r1.id="r1";r1.location="park";r1.movie.ticks=30;r1.movie.actors={{"hero",{0,0,0}}};r1.movie.moves={{"hero",0,30,{2,0,0}}};
  StoryScene r2;r2.id="r2";r2.location="park";r2.movie.ticks=30;r2.movie.actors={{"friend",{0,0,0}},{"hero",{7,0,0}}};
  auto reordered=compile_story({r1,r2});
  check(close(reordered[1].frames.front().actors[1].position.x,2),"actor lookup by stable ID");

  rejects([&]{compile_story({a,a});},"duplicate scene accepted");
  rejects([&]{StoryScene bad=a;bad.movie.fps=24;compile_story({a,bad});},"mixed fps accepted");
  rejects([&]{StoryScene bad=b;bad.movie.ticks=30;bad.movie.moves={{"hero",0,30,{20,0,0}}};compile_story({a,bad});},"excess speed accepted");
  std::cout<<"story tests passed\n";
  return 0;
 }catch(const std::exception& e){std::cerr<<"story tests failed: "<<e.what()<<'\n';return 1;}
}
