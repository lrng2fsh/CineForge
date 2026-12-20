#pragma once
#include "movie_ir.hpp"
#include "assets.hpp"
#include "world.hpp"
#include <queue>
#include <map>
#include <limits>
namespace cineforge {
struct NavObstacle { Vec3 center; double radius; };
inline double planar_distance(Vec3 a,Vec3 b){return std::hypot(a.x-b.x,a.z-b.z);}
inline double asset_footprint(const std::vector<AssetPart>& parts){
 double r=0;
 for(const auto& p:parts)r=std::max(r,std::hypot(std::abs(p.geometry.center.x)+p.geometry.size.x/2,std::abs(p.geometry.center.z)+p.geometry.size.z/2));
 return r;
}
inline NavObstacle scenery_obstacle(const Prop& p){
 return {p.position,p.scale*(p.kind==PropKind::tree?std::hypot(0.6,0.6):std::hypot(0.4,0.35))};
}
class Navigator {
 double extent,clearance,step;
 int side;
 std::vector<NavObstacle> obstacles;
 bool inside(Vec3 p)const{return finite(p)&&std::abs(p.y)<1e-8&&std::abs(p.x)<=extent-clearance&&std::abs(p.z)<=extent-clearance;}
 Vec3 point(int i)const{return {-extent+(i%side)*step,0,-extent+(i/side)*step};}
public:
 explicit Navigator(std::vector<NavObstacle> obs,double e=10,double c=0.85):extent(e),clearance(c),obstacles(std::move(obs)){
  if(!std::isfinite(e)||e<4||e>25||!std::isfinite(c)||c<=0||c>2||obstacles.size()>256)throw std::invalid_argument("navigation bounds");
  for(auto& o:obstacles)if(!finite(o.center)||!std::isfinite(o.radius)||o.radius<0||o.radius>100)throw std::invalid_argument("navigation obstacle");
  side=static_cast<int>(std::ceil(2*extent/0.5))+1;step=2*extent/(side-1);
 }
 bool clear(Vec3 a,Vec3 b)const{
  if(!inside(a)||!inside(b))return false;
  double dx=b.x-a.x,dz=b.z-a.z,den=dx*dx+dz*dz;
  for(auto& o:obstacles){
   double u=den>0?std::clamp(((o.center.x-a.x)*dx+(o.center.z-a.z)*dz)/den,0.0,1.0):0;
   if(std::hypot(a.x+u*dx-o.center.x,a.z+u*dz-o.center.z)<=o.radius+clearance)return false;
  }
  return true;
 }
 std::vector<Vec3> route(Vec3 start,Vec3 goal)const{
  if(!clear(start,start)||!clear(goal,goal))throw std::invalid_argument("navigation endpoint blocked");
  if(clear(start,goal))return {start,goal};
  const int n=side*side,source=n,target=n+1;
  auto coord=[&](int i){return i==source?start:i==target?goal:point(i);};
  std::vector<double> cost(n+2,std::numeric_limits<double>::infinity());
  std::vector<int> parent(n+2,-1);
  using Entry=std::pair<double,int>;
  std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> open;
  cost[source]=0;open.push({planar_distance(start,goal),source});
  auto relax=[&](int a,int b){
   auto p=coord(a),q=coord(b);
   double next=cost[a]+planar_distance(p,q);
   if(next+1e-9>=cost[b]||!clear(p,q))return;
   cost[b]=next;parent[b]=a;open.push({next+planar_distance(q,goal),b});
  };
  while(!open.empty()){
   auto [priority,i]=open.top();open.pop();
   if(priority>cost[i]+planar_distance(coord(i),goal)+1e-8)continue;
   if(i==target)break;
   if(i==source){
    int x=static_cast<int>(std::round((start.x+extent)/step)),z=static_cast<int>(std::round((start.z+extent)/step));
    for(int dz=-2;dz<=2;++dz)for(int dx=-2;dx<=2;++dx)if(x+dx>=0&&x+dx<side&&z+dz>=0&&z+dz<side)relax(i,(z+dz)*side+x+dx);
   }else{
    if(planar_distance(coord(i),goal)<=3*step)relax(i,target);
    int x=i%side,z=i/side;
    for(int dz=-1;dz<=1;++dz)for(int dx=-1;dx<=1;++dx)if((dx||dz)&&x+dx>=0&&x+dx<side&&z+dz>=0&&z+dz<side)relax(i,(z+dz)*side+x+dx);
   }
  }
  if(parent[target]<0)throw std::invalid_argument("navigation no route");
  std::vector<Vec3> raw;
  for(int i=target;i!=-1;i=parent[i])raw.push_back(coord(i));
  std::reverse(raw.begin(),raw.end());
  std::vector<Vec3> result{start};
  for(size_t i=0;i+1<raw.size();){
   size_t j=raw.size()-1;
   while(j>i+1&&!clear(raw[i],raw[j]))--j;
   if(planar_distance(result.back(),raw[j])>1e-9)result.push_back(raw[j]);
   i=j;
  }
  return result;
 }
};
inline MovieIR route_movie(MovieIR movie,const Navigator& nav){
 validate(movie);
 if(movie.moves.size()>256)throw std::invalid_argument("navigation move limit");
 std::map<std::string,Vec3> positions;
 for(auto& a:movie.actors){if(!nav.clear(a.start,a.start))throw std::invalid_argument("navigation actor start blocked");positions[a.id]=a.start;}
 auto moves=movie.moves;movie.moves.clear();
 std::stable_sort(moves.begin(),moves.end(),[](auto& a,auto& b){return a.begin<b.begin;});
 for(auto& m:moves){
  auto path=nav.route(positions.at(m.actor),m.destination);
  positions[m.actor]=m.destination;
  if(path.size()<=2){movie.moves.push_back(m);continue;}
  unsigned count=static_cast<unsigned>(path.size()-1),duration=m.end-m.begin;
  if(duration<count)throw std::invalid_argument("navigation insufficient ticks");
  double total=0;for(size_t i=1;i<path.size();++i)total+=planar_distance(path[i-1],path[i]);
  unsigned previous=m.begin;double cumulative=0;
  for(unsigned i=1;i<=count;++i){
   cumulative+=planar_distance(path[i-1],path[i]);
   unsigned end=i==count?m.end:std::clamp(m.begin+static_cast<unsigned>(std::round(duration*cumulative/total)),previous+1,m.end-(count-i));
   movie.moves.push_back({m.actor,previous,end,path[i],m.style});previous=end;
  }
 }
 validate(movie);return movie;
}
}
