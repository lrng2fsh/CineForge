#include "text_director.hpp"
#include "story.hpp"
#include <iostream>

using namespace cineforge;
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class F> void rejects(F f){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error("invalid combat accepted");}
int main(){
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
 std::cout<<"combat tests passed\n";
}
