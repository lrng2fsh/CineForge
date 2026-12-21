#pragma once
#include "movie_ir.hpp"
namespace cineforge {
struct ShotIR {
 unsigned begin,end; std::string kind,actor; unsigned blend=0;
 double distance=0,height=0.15,side=0.3;
 bool repair=false;
};
inline void direct_shots(std::vector<SceneSample>& frames,std::vector<ShotIR> shots){
 if(frames.empty()||shots.size()>10000)throw std::invalid_argument("shots");
 std::sort(shots.begin(),shots.end(),[](auto& a,auto& b){return a.begin<b.begin;});
 unsigned last=0;
 for(auto& s:shots){
 if(s.begin<last||s.begin>=s.end||s.end>frames.size()||s.blend>s.end-s.begin||
    (s.kind!="wide"&&s.kind!="close"&&s.kind!="medium"&&s.kind!="reaction")||
    !std::isfinite(s.distance)||(s.distance!=0&&(s.distance<0.8||s.distance>12))||
    !std::isfinite(s.height)||s.height<-2||s.height>5||
    !std::isfinite(s.side)||s.side<-1||s.side>1)throw std::invalid_argument("shot");
 last=s.end;
 Vec3 prior_camera=frames[s.begin?s.begin-1:0].camera,prior_target=frames[s.begin?s.begin-1:0].target;
 for(unsigned t=s.begin;t<s.end;++t){
 auto& f=frames[t];
 if(s.kind!="wide"){
 auto a=std::find_if(f.actors.begin(),f.actors.end(),[&](auto& x){return x.id==s.actor;});
 if(a==f.actors.end())throw std::invalid_argument("shot actor");
 if(!a->visible)throw std::invalid_argument("shot actor not visible");
 double targetHeight=s.kind=="medium"?(a->downed?0.65:1.0):(a->downed?0.75:1.55);
 f.target={a->position.x,a->position.y+targetHeight,a->position.z};
 // Frame non-wide shots from in front of the actor's facing direction with an
 // editable three-quarter offset; custom distance/height/side repair framing.
 double distance=s.distance>0?s.distance:(s.kind=="medium"?3.0:1.8);
 double yaw=a->yaw;
 double side=s.side*distance;
 f.camera={f.target.x+std::sin(yaw)*distance+std::cos(yaw)*side,
           f.target.y+s.height,
           f.target.z+std::cos(yaw)*distance-std::sin(yaw)*side};
 }
 if(s.blend&&t-s.begin<s.blend){
 double u=double(t-s.begin+1)/s.blend;u=u*u*(3-2*u);
 auto mix=[&](Vec3 a,Vec3 b){return Vec3{a.x+(b.x-a.x)*u,a.y+(b.y-a.y)*u,a.z+(b.z-a.z)*u};};
 f.camera=mix(prior_camera,f.camera);f.target=mix(prior_target,f.target);
 }
 }
 }
}
}
