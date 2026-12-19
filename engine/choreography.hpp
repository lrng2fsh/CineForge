#pragma once
#include "core.hpp"
#include <cmath>
#include <stdexcept>
#include <algorithm>
namespace cineforge {
struct EncounterFrame { double time; Vec3 a,b,camera,target; double gait_a,gait_b; };
inline std::vector<EncounterFrame> encounter(double separation,double gap,double seconds,unsigned fps){
 if(!std::isfinite(separation)||!std::isfinite(gap)||!std::isfinite(seconds)||gap<1||separation<=gap||seconds<1||fps==0||seconds*fps>100000)throw std::invalid_argument("encounter");
 auto n=static_cast<unsigned>(std::ceil(seconds*fps));
 std::vector<EncounterFrame> out;
 for(unsigned i=0;i<=n;++i){
 double t=std::min(double(i)/fps,seconds), u=t/seconds;
 double progress=std::min(u/0.7,1.0);
 double x=(separation-(separation-gap)*progress)/2;
 double gait=u<0.7?0.45*std::sin(t*12):0;
 double distance=std::max(4.0,2*x+2);
 out.push_back({t,{-x,0,0},{x,0,0},{0,2.5,distance},{0,0.9,0},gait,-gait});
 }return out;
}
}
