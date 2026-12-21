#pragma once
#include "navigation.hpp"
#include "shots.hpp"
#include "world.hpp"
#include <limits>
namespace cineforge {
inline double distance_squared(Vec3 a,Vec3 b){return (a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y)+(a.z-b.z)*(a.z-b.z);}
inline double segment_distance_squared(Vec3 a,Vec3 b,Vec3 p){
 Vec3 d{b.x-a.x,b.y-a.y,b.z-a.z};
 double n=distance_squared(a,b);
 double u=n>0?std::clamp(((p.x-a.x)*d.x+(p.y-a.y)*d.y+(p.z-a.z)*d.z)/n,0.0,1.0):0;
 return distance_squared({a.x+u*d.x,a.y+u*d.y,a.z+u*d.z},p);
}
inline double obstruction_score(Vec3 camera,Vec3 target,const std::vector<Prop>& props){
 double score=0;
 for(auto& p:props){
  double radius=p.scale*(p.kind==PropKind::tree?0.9:0.6);
  Vec3 center{p.position.x,p.position.y+(p.kind==PropKind::tree?1.1:0.35)*p.scale,p.position.z};
  if(segment_distance_squared(camera,target,center)<radius*radius)score+=10;
  if(distance_squared(camera,center)<(radius+0.3)*(radius+0.3))score+=100;
 }
 return score;
}
inline double obstruction_score(Vec3 camera,Vec3 target,const std::vector<Prop>& props,const std::vector<NavObstacle>& obstacles){
 double score=obstruction_score(camera,target,props);
 double dx=target.x-camera.x,dz=target.z-camera.z,den=dx*dx+dz*dz;
 for(auto& o:obstacles){
  double u=den>0?std::clamp(((o.center.x-camera.x)*dx+(o.center.z-camera.z)*dz)/den,0.0,1.0):0;
  double line=std::hypot(camera.x+u*dx-o.center.x,camera.z+u*dz-o.center.z);
  if(line<=o.radius+0.15)score+=20;
  if(std::hypot(camera.x-o.center.x,camera.z-o.center.z)<o.radius+0.4)score+=100;
 }
 return score;
}
inline Vec3 compose_camera(Vec3 camera,Vec3 target,const std::vector<Prop>& props){
 Vec3 best=camera;double score=obstruction_score(camera,target,props);
 for(double angle:{-0.35,0.35,-0.7,0.7}){
  double x=camera.x-target.x,z=camera.z-target.z;
  Vec3 candidate{target.x+x*std::cos(angle)+z*std::sin(angle),camera.y,target.z+z*std::cos(angle)-x*std::sin(angle)};
  if((candidate.z-target.z)*(camera.z-target.z)<0)continue;
  double cost=obstruction_score(candidate,target,props)+std::abs(angle);
  if(cost<score){score=cost;best=candidate;}
 }
 return best;
}
inline void stabilize_cameras(std::vector<SceneSample>& frames,const std::vector<ShotIR>& shots,unsigned radius=2){
 if(frames.empty()||radius>8)throw std::invalid_argument("camera stabilization bounds");
 std::vector<unsigned> cuts{0,static_cast<unsigned>(frames.size())};
 for(auto& s:shots){
  if(s.begin>=s.end||s.end>frames.size())throw std::invalid_argument("camera stabilization shot");
  cuts.push_back(s.begin);cuts.push_back(s.end);
 }
 std::sort(cuts.begin(),cuts.end());cuts.erase(std::unique(cuts.begin(),cuts.end()),cuts.end());
 std::vector<Vec3> original(frames.size());
 for(size_t t=0;t<frames.size();++t)original[t]=frames[t].camera;
 for(size_t i=0;i+1<cuts.size();++i){
  unsigned begin=cuts[i],end=cuts[i+1];
  if(end-begin<2||radius==0)continue;
  for(unsigned t=begin;t<end;++t){
   Vec3 total{0,0,0};double weight=0;
   unsigned lo=t>begin+radius?t-radius:begin;
   unsigned hi=std::min(end-1,t+radius);
   for(unsigned k=lo;k<=hi;++k){
    double w=double(radius+1-(k>t?k-t:t-k));
    total.x+=original[k].x*w;total.y+=original[k].y*w;total.z+=original[k].z*w;weight+=w;
   }
   frames[t].camera={total.x/weight,total.y/weight,total.z/weight};
  }
 }
}
inline Vec3 compose_camera(Vec3 camera,Vec3 target,const std::vector<Prop>& props,const std::vector<NavObstacle>& obstacles){
 Vec3 best=compose_camera(camera,target,props);
 double score=obstruction_score(best,target,props,obstacles);
 for(double angle:{-0.35,0.35,-0.7,0.7}){
  double x=camera.x-target.x,z=camera.z-target.z;
  Vec3 candidate{target.x+x*std::cos(angle)+z*std::sin(angle),camera.y,target.z+z*std::cos(angle)-x*std::sin(angle)};
  if((candidate.z-target.z)*(camera.z-target.z)<0)continue;
  double cost=obstruction_score(candidate,target,props,obstacles)+std::abs(angle);
  if(cost<score){score=cost;best=candidate;}
 }
 return best;
}
}
