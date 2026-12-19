#include "shots.hpp"
int main(){
 using namespace cineforge;
 MovieIR m;m.ticks=60;m.actors={{"a",{0,0,0}},{"b",{2,0,0}}};
 auto f=compile_movie(m);auto original=f;
 direct_shots(f,{{0,20,"wide","",0},{20,40,"close","a",0},{40,61,"reaction","b",5}});
 if(f[0].camera.z!=original[0].camera.z||f[20].target.x!=0||f[45].target.x!=2||f[40].target.x<=0||f[40].target.x>=2||f[45].actors[1].position.x!=2)return 1;
 try{direct_shots(f,{{0,10,"close","missing",0}});return 2;}catch(const std::invalid_argument&){}
 try{direct_shots(f,{{0,10,"wide","",0},{9,20,"wide","",0}});return 3;}catch(const std::invalid_argument&){}
 return 0;
}
