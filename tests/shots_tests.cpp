#include "shots.hpp"
#include <cmath>
#include <limits>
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
 // Editable framing overrides: distance 4, side -0.5 (lateral -2), height 1.0.
 MovieIR custom;custom.ticks=30;custom.actors={{"a",{0,0,0}}};
 auto cf=compile_movie(custom);
 direct_shots(cf,{{0,31,"close","a",0,4.0,1.0,-0.5}});
 if(std::abs(cf[15].camera.x+2.0)>1e-9||std::abs(cf[15].camera.z-4.0)>1e-9||std::abs(cf[15].camera.y-2.55)>1e-9||std::abs(cf[15].target.y-1.55)>1e-9)return 5;
 // Downed focused framing lowers the target instead of aiming above the body.
 MovieIR downed;downed.ticks=30;downed.actors={{"a",{0,0,0},false,false,true}};
 auto df=compile_movie(downed);
 direct_shots(df,{{0,31,"close","a",0}});
 if(std::abs(df[15].target.y-0.75)>1e-9)return 6;
 // Invalid framing values reject explicitly.
 auto bad=compile_movie(custom);
 try{direct_shots(bad,{{0,31,"close","a",0,0.5,0.15,0.3}});return 7;}catch(const std::invalid_argument&){}
 bad=compile_movie(custom);
 try{direct_shots(bad,{{0,31,"close","a",0,0,0.15,2.0}});return 8;}catch(const std::invalid_argument&){}
 bad=compile_movie(custom);
 try{direct_shots(bad,{{0,31,"close","a",0,0,std::numeric_limits<double>::quiet_NaN(),0.3}});return 9;}catch(const std::invalid_argument&){}
 // Hidden actors cannot be the subject of a focused shot.
 MovieIR hidden;hidden.ticks=30;hidden.actors={{"a",{0,0,0}}};hidden.presence={{"a","enter",10,20,1}};
 auto hf=compile_movie(hidden);
 try{direct_shots(hf,{{0,10,"close","a",0}});return 10;}catch(const std::invalid_argument&){}
 hf=compile_movie(hidden);direct_shots(hf,{{10,20,"close","a",0}});
 return 0;
}
