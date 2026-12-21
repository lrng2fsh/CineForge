#include "composition.hpp"
#include <cmath>
int main(){
 using namespace cineforge;
 Vec3 c{0,1.1,5},t{0,1.1,0};
 std::vector<Prop> props={{PropKind::tree,{0,0,3},1}};
 auto chosen=compose_camera(c,t,props);
 if(obstruction_score(chosen,t,props)>=obstruction_score(c,t,props)||chosen.z<0)return 1;
 if(distance_squared(compose_camera(c,t,{}),c)!=0)return 2;
 // Stage obstacle discs also repair line-of-sight and camera penetration.
 std::vector<NavObstacle> obstacles={{{0,0,2.5},1.2}};
 auto clear=compose_camera(c,t,{},obstacles);
 if(obstruction_score(clear,t,{},obstacles)>=obstruction_score(c,t,{},obstacles))return 3;
 if((clear.z-t.z)*(c.z-t.z)<0)return 4;
 if(obstruction_score(c,t,{},obstacles)<=obstruction_score(c,t,{},{}))return 5;
 // A camera placed inside an obstacle footprint is strongly penalized.
 Vec3 inside{0,1.1,2.5};
 if(obstruction_score(inside,t,{},obstacles)<100)return 6;
 return 0;
}
