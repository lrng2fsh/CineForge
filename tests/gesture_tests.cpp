#include "capabilities.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace cineforge;
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F f,const char* message="invalid gesture input accepted"){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error(message);}
int main(){
 try{
  auto registry=default_capabilities();
  MovieIR movie;movie.ticks=60;movie.actors={{"hero",{0,0,0}}};
  registry.expand({"nod","hero",0,30,{1,0,0}},movie);
  registry.expand({"shake","hero",30,60,{1,0,0}},movie);
  validate(movie);
  auto frames=compile_movie(movie);
  check(frames.size()==61,"gesture frame count");
  check(frames[0].actors[0].pose[PoseChannel::HeadPitch]==0.0,"nod start reset");
  check(frames[15].actors[0].pose[PoseChannel::HeadPitch]>0.4,"nod pitch peak");
  check(frames[29].actors[0].pose[PoseChannel::HeadPitch]>0.0,"nod returns gradually");
  check(frames[30].actors[0].pose[PoseChannel::HeadPitch]==0.0,"nod end reset");
  check(frames[30].actors[0].pose[PoseChannel::HeadYaw]==0.0,"shake start reset");
  check(frames[38].actors[0].pose[PoseChannel::HeadYaw]>0.3,"shake right peak");
  check(std::abs(frames[45].actors[0].pose[PoseChannel::HeadYaw])<1e-9,"shake centre crossing");
  check(frames[52].actors[0].pose[PoseChannel::HeadYaw]<-0.3,"shake left peak");
  check(frames[60].actors[0].pose[PoseChannel::HeadYaw]==0.0,"shake end reset");
  auto again=compile_movie(movie);
  for(size_t t=0;t<frames.size();++t)check(frames[t].actors[0].pose==again[t].actors[0].pose,"gesture determinism");
  // Intensity scales and zero intensity is valid but neutral.
  MovieIR half;half.ticks=30;half.actors={{"hero",{0,0,0}}};
  registry.expand({"nod","hero",0,30,{0.5,0,0}},half);
  auto halfFrames=compile_movie(half);
  check(std::abs(halfFrames[15].actors[0].pose[PoseChannel::HeadPitch]-0.225)<1e-6,"nod intensity scaling");
  MovieIR zero;zero.ticks=30;zero.actors={{"hero",{0,0,0}}};
  registry.expand({"shake","hero",0,30,{0,0,0}},zero);
  auto zeroFrames=compile_movie(zero);
  check(zeroFrames[10].actors[0].pose[PoseChannel::HeadYaw]==0.0,"zero shake neutral");
  // Gestures may overlap other kinds but not same-kind windows, and have bounded duration/intensity.
  MovieIR combo;combo.ticks=60;combo.actors={{"hero",{0,0,0}}};
  registry.expand({"nod","hero",0,30,{1,0,0}},combo);
  registry.expand({"wave","hero",0,30,{0,0,0}},combo);
  registry.expand({"shake","hero",30,60,{1,0,0}},combo);
  auto comboFrames=compile_movie(combo);
  check(comboFrames[15].actors[0].wave>0.8&&comboFrames[15].actors[0].pose[PoseChannel::HeadPitch]>0.4,"combo gesture overlap");
  rejects([&]{MovieIR bad;bad.ticks=30;bad.actors={{"hero",{0,0,0}}};bad.poses={{"hero","nod",0,10,{2,0,0}}};validate(bad);},"overnod intensity accepted");
  rejects([&]{MovieIR bad;bad.ticks=30;bad.actors={{"hero",{0,0,0}}};bad.poses={{"hero","shake",0,5,{1,0,0}}};validate(bad);},"short gesture accepted");
  rejects([&]{MovieIR bad;bad.ticks=200;bad.actors={{"hero",{0,0,0}}};bad.poses={{"hero","nod",0,150,{1,0,0}}};validate(bad);},"long gesture accepted");
  rejects([&]{MovieIR bad;bad.ticks=30;bad.actors={{"hero",{0,0,0}}};bad.poses={{"hero","nod",0,20,{1,0,0}},{"hero","nod",10,30,{1,0,0}}};validate(bad);},"overlapping nods accepted");
  std::cout<<"gesture tests passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<"gesture tests failed: "<<e.what()<<'\n';return 1;}
}
