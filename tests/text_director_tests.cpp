#include "text_director.hpp"
#include <iostream>
#include <stdexcept>

using namespace cineforge;
void check(bool good,const char* reason){if(!good)throw std::runtime_error(reason);}
template<class F> void rejects(F f){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error("invalid prompt accepted");}
int main(){
 auto a=plan_text("A hero meets a zombie. The hero says \"Stay back!\". The zombie says \"Grrrr!\". Next scene. The hero waves.",12);
 check(a.scenes.size()==2,"scene count");
 check(a.appearances.at("zombie").skin.g>a.appearances.at("zombie").skin.r,"zombie color");
 unsigned frames=0;
 for(auto& s:a.scenes){frames+=s.movie.ticks+1;validate(s.movie);}
 check(frames==360,"duration");
 auto first=compile_movie(a.scenes.front().movie),second=compile_movie(a.scenes.back().movie);
 check(planar_distance(first.back().actors[0].position,second.front().actors[0].position)<1e-9,"position continuity");
 check(first.back().actors[0].yaw==second.front().actors[0].yaw,"yaw continuity");
 check(a.scenes[0].dialogue[0].text=="Stay back!","literal dialogue");
 auto b=plan_text("A villager named Ada. A traveler named Ben. Ada says \"Hi Ben. Welcome!\". Ben waves. Ada walks left.",8);
 check(b.appearances.contains("ada")&&b.appearances.contains("ben"),"named actors");
 check(b.scenes[0].dialogue[0].text=="Hi Ben. Welcome!","punctuation");
 auto c=plan_text("Sam walks left. Sam faces Lee. Lee says \"Hello\\friend\". Sam waits.",9);
 check(story_json(c).find("Hello\\\\friend")!=std::string::npos,"JSON escaping");
 check(story_json(a)==story_json(plan_text("A hero meets a zombie. The hero says \"Stay back!\". The zombie says \"Grrrr!\". Next scene. The hero waves.",12)),"determinism");
 rejects([]{plan_text("A hero fights a zombie.",10);});
 rejects([]{plan_text("Alex says \"hi",10);});
 rejects([]{plan_text("Alex waves. Next scene.",10);});
 rejects([]{plan_text("Alex faces Alex.",10);});
 rejects([]{plan_text("A named A. B named B. C named C. A meets C.",10);});
 rejects([]{plan_text("Alex waves. Alex waits.",2);}); // two one-second beats plus boundary
 rejects([]{plan_text("Alex waves. Alex walks up.",10);});
 rejects([]{plan_text("Alex waves.",301);});
 std::cout<<"text director tests passed\n";
}
