#include "navigation.hpp"
#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (false)
using namespace cineforge;
int main(){
 Navigator nav({{{0,0,0},1.0}},6,0.5);
 Vec3 start{-4,0,0},goal{4,0,0};
 CHECK(!nav.clear(start,goal));
 auto path=nav.route(start,goal),again=nav.route(start,goal);
 CHECK(path.size()>2&&path.size()==again.size());
 for(size_t i=0;i<path.size();++i){
  CHECK(planar_distance(path[i],again[i])<1e-9);
  if(i)CHECK(nav.clear(path[i-1],path[i]));
 }
 CHECK(planar_distance(path.front(),start)<1e-9&&planar_distance(path.back(),goal)<1e-9);
 CHECK(nav.route({-4,0,3},{4,0,3}).size()==2);
 MovieIR m;m.ticks=120;m.actors={{"hero",start}};
 m.moves={{"hero",10,90,goal},{"hero",90,120,{4,0,3}}};
 auto routed=route_movie(m,nav);
 CHECK(routed.moves.size()>2&&routed.moves.front().begin==10&&routed.moves.back().end==120);
 auto frames=compile_movie(routed);
 for(size_t i=1;i<frames.size();++i)CHECK(nav.clear(frames[i-1].actors[0].position,frames[i].actors[0].position));
 CHECK(planar_distance(frames[90].actors[0].position,goal)<1e-9);
 CHECK(planar_distance(frames.back().actors[0].position,{4,0,3})<1e-9);
 try{nav.route(start,{0,0,0});return 1;}catch(const std::invalid_argument&){}
 Navigator wall({{{0,0,-4},2},{{0,0,0},2},{{0,0,4},2}},6,0.5);
 try{wall.route(start,goal);return 2;}catch(const std::invalid_argument&){}
 m.moves={{"hero",0,1,goal}};
 try{route_movie(m,nav);return 3;}catch(const std::invalid_argument&){}
 auto r=asset_footprint(prop_asset("table",1,{1,1,1}));
 CHECK(r>=0.98&&r<1.0);
 CHECK(scenery_obstacle({PropKind::tree,{0,0,0},1}).radius>0.84);
 std::vector<NavObstacle> scene;
 for(auto& p:generate_world(42,32,8.0))scene.push_back(scenery_obstacle(p));
 // Slightly offset the chair so the reserved corridor has a safe detour.
 scene.push_back({{0,0,-0.3},asset_footprint(prop_asset("chair",1,{0.45,0.25,0.12}))});
 Navigator demo(scene);
 auto demo_path=demo.route({-3,0,0},{3,0,0});
 CHECK(demo_path.size()>2);
 for(size_t i=1;i<demo_path.size();++i)CHECK(demo.clear(demo_path[i-1],demo_path[i]));
 return 0;
}
