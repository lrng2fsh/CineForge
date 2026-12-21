#include "movie_ir.hpp"
int main(){
 using namespace cineforge;
 MovieIR m; m.ticks=60;m.actors={{"a",{0,0,0}},{"b",{4,0,0}}};m.moves={{"a",0,30,{1,0,0}},{"b",15,45,{2,0,0}},{"a",30,60,{1,0,1}}};
 auto f=compile_movie(m);
 if(f.size()!=61||f[15].actors[0].position.x!=0.5||f.back().actors[0].position.z!=1||f.back().actors[1].position.x!=2)return 1;
 m.moves.push_back({"a",20,40,{0,0,0}});try{compile_movie(m);return 2;}catch(const std::invalid_argument&){}
 MovieIR fade;fade.ticks=20;fade.actors={{"a",{0,0,0}}};
 fade.fades={{0,5,1,0,{0,0,0}},{5,21,0,1,{0.2,0.1,0.0}}};
 validate(fade);auto ff=compile_movie(fade);
 if(std::abs(ff[0].fade-1)>1e-9||std::abs(ff[4].fade)>1e-9||std::abs(ff[5].fade)>1e-9||std::abs(ff[20].fade-1)>1e-9||ff[20].fade_color.r!=0.2)return 3;
 auto bad=fade;bad.fades[1].begin=4;try{compile_movie(bad);return 4;}catch(const std::invalid_argument&){}
 bad=fade;bad.fades[1].end=22;try{compile_movie(bad);return 5;}catch(const std::invalid_argument&){}
 bad=fade;bad.fades[0].from=1.5;try{compile_movie(bad);return 6;}catch(const std::invalid_argument&){}
 bad=fade;bad.fades[0].color={1.2,0,0};try{compile_movie(bad);return 7;}catch(const std::invalid_argument&){}
 return 0;
}
