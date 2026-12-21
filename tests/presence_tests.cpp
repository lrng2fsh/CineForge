#include "capabilities.hpp"
#include "objects.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace cineforge;
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F f,const char* message="invalid presence input accepted"){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error(message);}
int main(){
 try{
  auto close=[](double a,double b){return std::abs(a-b)<1e-6;};
  // Enter/exit slide windows, visibility state, gait and deterministic reset.
  auto registry=default_capabilities();
  MovieIR movie;movie.ticks=120;movie.actors={{"hero",{0,0,0}}};
  registry.expand({"enter","hero",10,40,{0,0,0},"left"},movie);
  registry.expand({"exit","hero",70,100,{0,0,0},"right"},movie);
  validate(movie);
  auto frames=compile_movie(movie);
  check(frames.size()==121,"presence frame count");
  check(!frames[0].actors[0].visible&&!frames[9].actors[0].visible,"actor visible before enter");
  check(frames[10].actors[0].visible&&frames[10].actors[0].presence_x<-3.9,"enter starts offscreen");
  check(frames[25].actors[0].visible&&frames[25].actors[0].presence_x<-0.5&&frames[25].actors[0].presence_x>-3.9,"enter slide interpolation");
  check(frames[25].actors[0].gait!=0.0,"presence gait");
  check(frames[40].actors[0].visible&&frames[40].actors[0].presence_x==0.0,"enter settles");
  check(frames[55].actors[0].visible&&frames[55].actors[0].presence_x==0.0,"visible between presence actions");
  check(frames[70].actors[0].visible&&frames[70].actors[0].presence_x==0.0,"exit starts at zero offset");
  check(frames[85].actors[0].presence_x>0.5&&frames[85].actors[0].presence_x<3.9,"exit slide interpolation");
  check(!frames[100].actors[0].visible&&!frames[120].actors[0].visible,"actor hidden after exit");
  check(frames[100].actors[0].presence_x==0.0,"hidden offset reset");
  auto again=compile_movie(movie);
  for(size_t t=0;t<frames.size();++t)check(frames[t].actors[0].visible==again[t].actors[0].visible&&frames[t].actors[0].presence_x==again[t].actors[0].presence_x,"presence determinism");
  // Auto side uses the actor's stage position; right/left override explicit side.
  MovieIR autoMovie;autoMovie.ticks=30;autoMovie.actors={{"hero",{-2,0,0}}};
  registry.expand({"enter","hero",0,30,{0,0,0},"auto"},autoMovie);
  auto autoFrames=compile_movie(autoMovie);
  check(autoFrames[0].actors[0].visible&&autoFrames[0].actors[0].presence_x<0.0,"auto left entry");
  MovieIR rightMovie;rightMovie.ticks=30;rightMovie.actors={{"hero",{-2,0,0}}};
  registry.expand({"enter","hero",0,30,{0,0,0},"right"},rightMovie);
  check(compile_movie(rightMovie)[0].actors[0].presence_x>0.0,"explicit right entry");
  // Re-entry restores visibility with a fresh slide.
  MovieIR reentry;reentry.ticks=100;reentry.actors={{"hero",{0,0,0}}};
  registry.expand({"exit","hero",10,30,{0,0,0},"left"},reentry);
  registry.expand({"enter","hero",60,80,{0,0,0},"right"},reentry);
  auto reentryFrames=compile_movie(reentry);
  check(reentryFrames[0].actors[0].visible&&!reentryFrames[30].actors[0].visible&&!reentryFrames[59].actors[0].visible,"exit interval");
  check(reentryFrames[60].actors[0].visible&&reentryFrames[60].actors[0].presence_x>3.9,"re-entry start");
  check(reentryFrames[80].actors[0].visible&&reentryFrames[80].actors[0].presence_x==0.0,"re-entry settle");
  // Invalid bounds, alternation and conflicting actions reject explicitly.
  rejects([&]{MovieIR bad;bad.ticks=30;bad.actors={{"hero",{0,0,0}}};bad.presence={{"missing","enter",0,10,1}};validate(bad);},"unknown actor presence accepted");
  rejects([&]{MovieIR bad;bad.ticks=30;bad.actors={{"hero",{0,0,0}}};bad.presence={{"hero","enter",0,10,1},{"hero","enter",20,30,1}};validate(bad);},"repeated enter accepted");
  rejects([&]{MovieIR bad;bad.ticks=30;bad.actors={{"hero",{0,0,0}}};bad.presence={{"hero","enter",0,20,1},{"hero","exit",10,30,1}};validate(bad);},"overlapping presence accepted");
  rejects([&]{MovieIR bad;bad.ticks=30;bad.actors={{"hero",{0,0,0}}};bad.presence={{"hero","enter",0,20,2}};validate(bad);},"invalid side accepted");
  rejects([&]{MovieIR bad;bad.ticks=30;bad.actors={{"hero",{0,0,0}}};bad.moves={{"hero",0,10,{1,0,0}}};bad.presence={{"hero","enter",0,20,-1}};validate(bad);},"move during presence accepted");
  rejects([&]{MovieIR bad;bad.ticks=30;bad.actors={{"hero",{0,0,0}}};bad.poses={{"hero","wave",0,10,{0,0,0}}};bad.presence={{"hero","enter",0,20,-1}};validate(bad);},"wave during presence accepted");
  rejects([&]{MovieIR bad;bad.ticks=30;bad.actors={{"hero",{0,0,0}},{"other",{2,0,0}}};bad.air={{"hero","jump",0,10}};bad.presence={{"hero","exit",0,20,1}};validate(bad);},"air during presence accepted");
  rejects([&]{MovieIR bad;bad.ticks=30;bad.actors={{"hero",{0,0,0}},{"other",{1,0,0}}};bad.combat={{"strike","hero","other",0,10}};bad.presence={{"other","exit",0,20,1}};validate(bad);},"combat during presence accepted");
  // A hidden gaze target is rejected at sampling; a face pose may overlap presence.
  {
   MovieIR bad;bad.ticks=30;bad.actors={{"hero",{0,0,0}},{"other",{2,0,0}}};
   bad.poses={{"hero","gaze",0,10,{0,0,0},"other","neutral"}};
   bad.presence={{"other","enter",5,20,1}};
   rejects([&]{compile_movie(bad);},"hidden gaze target accepted");
  }
  {
   MovieIR good;good.ticks=30;good.actors={{"hero",{0,0,0}}};
   good.poses={{"hero","face",0,30,{0.5,0,0}}};
   good.presence={{"hero","enter",0,20,1}};
   auto result=compile_movie(good);
   check(close(result.front().actors[0].yaw,0.5),"face overlaps entry");
  }
  // Stage slides that pass through another visible actor reject for hand-authored scenes too.
  {
   MovieIR collision;collision.ticks=30;collision.actors={{"hero",{0,0,0}},{"other",{2,0,0}}};
   collision.presence={{"hero","enter",0,20,1}};
   validate(collision);
   rejects([&]{compile_movie(collision);},"presence slide through actor accepted");
   MovieIR hiddenOther=collision;
   hiddenOther.presence={{"hero","enter",0,20,1},{"other","exit",0,1,1}};
   validate(hiddenOther);
   (void)compile_movie(hiddenOther);
  }
  // Object events require a visible actor; an owned object can still be carried while hidden.
  {
   MovieIR movie2;movie2.ticks=30;movie2.actors={{"hero",{0,0,0}}};
   movie2.presence={{"hero","enter",10,20,1}};
   auto visibleFrames=compile_movie(movie2);
   std::vector<ObjectIR> objects={{"box",{0.15,0,0}}};
   std::vector<ObjectEvent> hiddenEvent={{0,"pickup","box","hero",""}};
   rejects([&]{compile_objects(visibleFrames,objects,hiddenEvent);},"hidden actor pickup accepted");
   std::vector<ObjectEvent> visibleEvent={{15,"pickup","box","hero",""}};
   auto ok=compile_objects(visibleFrames,objects,visibleEvent);
   check(ok[15][0].owner=="hero","visible pickup failed");
  }
  std::cout<<"presence tests passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<"presence tests failed: "<<e.what()<<'\n';return 1;}
}
