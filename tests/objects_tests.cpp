#include "objects.hpp"
int main(){
 using namespace cineforge;
 MovieIR m;m.ticks=60;m.actors={{"a",{0,0,0}},{"b",{0.8,0,0}}};m.moves={{"a",0,30,{0.5,0,0}}};
 auto frames=compile_movie(m);
 std::vector<ObjectIR> objects={{"box",{0,0,0}}};
 std::vector<ObjectEvent> events={{0,"pickup","box","a",""},{30,"exchange","box","a","b"},{60,"drop","box","b",""}};
 auto out=compile_objects(frames,objects,events);
 if(out[0][0].owner!="a"||out[30][0].owner!="b"||!out[60][0].owner.empty()||out[15][0].position.x==out[0][0].position.x)return 1;
 if(std::hypot(out[60][0].position.x-frames[60].actors[1].position.x,out[60][0].position.z-frames[60].actors[1].position.z)<0.4)return 3;
 events.push_back({31,"pickup","box","a",""});
 try{compile_objects(frames,objects,events);return 2;}catch(const std::invalid_argument&){}
 return 0;
}
