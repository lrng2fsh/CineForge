#include "shots.hpp"
int main(){
 using namespace cineforge;
 MovieIR m;m.ticks=60;m.actors={{"a",{0,0,0}},{"b",{2,0,0}}};
 auto f=compile_movie(m);auto original=f;
 direct_shots(f,{{0,20,"wide","",0},{20,40,"close","a",0},{40,61,"reaction","b",5}});
 if(f[0].camera.z!=original[0].camera.z||f[20].target.x!=0||f[45].target.x!=2||f[40].target.x<=0||f[40].target.x>=2||f[45].actors[1].position.x!=2)return 1;
 // A close shot of an actor facing +X places the camera on that side of the
 // actor so the face remains visible instead of showing a profile/back.
 MovieIR facing;facing.ticks=30;facing.actors={{"a",{0,0,0}}};
 facing.poses={{"a","face",0,1,{1.5707963267948966,0,0}}};
 auto g=compile_movie(facing);auto base=g;
 direct_shots(g,{{0,31,"close","a",0}});
 if(g[15].camera.x<=1.5||std::abs(g[15].camera.z+0.54)>0.01||g[15].target.x!=0)return 4;
 direct_shots(base,{{0,31,"wide","",0}});
 try{direct_shots(f,{{0,10,"close","missing",0}});return 2;}catch(const std::invalid_argument&){}
 try{direct_shots(f,{{0,10,"wide","",0},{9,20,"wide","",0}});return 3;}catch(const std::invalid_argument&){}
 return 0;
}
