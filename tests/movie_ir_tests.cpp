#include "movie_ir.hpp"
int main(){
 using namespace cineforge;
 MovieIR m; m.ticks=60;m.actors={{"a",{0,0,0}},{"b",{4,0,0}}};m.moves={{"a",0,30,{1,0,0}},{"b",15,45,{2,0,0}},{"a",30,60,{1,0,1}}};
 auto f=compile_movie(m);
 if(f.size()!=61||f[15].actors[0].position.x!=0.5||f.back().actors[0].position.z!=1||f.back().actors[1].position.x!=2)return 1;
 m.moves.push_back({"a",20,40,{0,0,0}});try{compile_movie(m);return 2;}catch(const std::invalid_argument&){}
 return 0;
}
