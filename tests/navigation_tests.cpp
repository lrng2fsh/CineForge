#include "navigation.hpp"
#include <cassert>
using namespace cineforge;
int main(){
 Navigator nav({{{0,0,0},1.0}},6,0.5);
 Vec3 start{-4,0,0},goal{4,0,0};
 assert(!nav.clear(start,goal));
 auto path=nav.route(start,goal),again=nav.route(start,goal);
 assert(path.size()>2&&path.size()==again.size());
 for(size_t i=0;i<path.size();++i){
  assert(planar_distance(path[i],again[i])<1e-9);
  if(i)assert(nav.clear(path[i-1],path[i]));
 }
 assert(planar_distance(path.front(),start)<1e-9&&planar_distance(path.back(),goal)<1e-9);
 assert(nav.route({-4,0,3},{4,0,3}).size()==2);
 MovieIR m;m.ticks=120;m.actors={{"hero",start}};
 m.moves={{"hero",10,90,goal},{"hero",90,120,{4,0,3}}};
 auto routed=route_movie(m,nav);
 assert(routed.moves.size()>2&&routed.moves.front().begin==10&&routed.moves.back().end==120);
 auto frames=compile_movie(routed);
 for(size_t i=1;i<frames.size();++i)assert(nav.clear(frames[i-1].actors[0].position,frames[i].actors[0].position));
 assert(planar_distance(frames[90].actors[0].position,goal)<1e-9);
 assert(planar_distance(frames.back().actors[0].position,{4,0,3})<1e-9);
 try{nav.route(start,{0,0,0});return 1;}catch(const std::invalid_argument&){}
 Navigator wall({{{0,0,-4},2},{{0,0,0},2},{{0,0,4},2}},6,0.5);
 try{wall.route(start,goal);return 2;}catch(const std::invalid_argument&){}
 m.moves={{"hero",0,1,goal}};
 try{route_movie(m,nav);return 3;}catch(const std::invalid_argument&){}
 auto r=asset_footprint(prop_asset("table",1,{1,1,1}));
 assert(r>=0.98&&r<1.0);
 assert(scenery_obstacle({PropKind::tree,{0,0,0},1}).radius>0.84);
 return 0;
}
