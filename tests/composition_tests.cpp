#include "composition.hpp"
int main(){
 using namespace cineforge;
 Vec3 c{0,1.1,5},t{0,1.1,0};
 std::vector<Prop> props={{PropKind::tree,{0,0,3},1}};
 auto chosen=compose_camera(c,t,props);
 if(obstruction_score(chosen,t,props)>=obstruction_score(c,t,props)||chosen.z<0)return 1;
 if(distance_squared(compose_camera(c,t,{}),c)!=0)return 2;
 return 0;
}
