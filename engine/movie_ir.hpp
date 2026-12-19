#pragma once
#include "core.hpp"
#include <string>
#include <set>
#include <cmath>
#include <stdexcept>
#include <algorithm>
namespace cineforge {
struct ActorIR { std::string id; Vec3 start; };
struct MoveIR { std::string actor; unsigned begin,end; Vec3 destination; };
struct MovieIR { unsigned version=1,fps=30,ticks=120; std::vector<ActorIR> actors; std::vector<MoveIR> moves; };
struct ActorSample { std::string id; Vec3 position; double gait; };
struct SceneSample { std::vector<ActorSample> actors; Vec3 camera,target; };
inline bool finite(Vec3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&std::abs(p.x)<=10000&&std::abs(p.y)<=10000&&std::abs(p.z)<=10000;}
inline void validate(const MovieIR& m){
 if(m.version!=1||m.fps<1||m.fps>120||m.ticks<1||m.ticks>100000||m.actors.empty()||m.actors.size()>64||m.moves.size()>10000)throw std::invalid_argument("movie bounds");
 std::set<std::string> ids;
 for(auto& a:m.actors)if(a.id.empty()||!ids.insert(a.id).second||!finite(a.start))throw std::invalid_argument("actor");
 for(auto& x:m.moves)if(!ids.count(x.actor)||x.begin>=x.end||x.end>m.ticks||!finite(x.destination))throw std::invalid_argument("move");
 for(size_t i=0;i<m.moves.size();++i)for(size_t j=0;j<i;++j){auto& a=m.moves[i];auto& b=m.moves[j];if(a.actor==b.actor&&a.begin<b.end&&b.begin<a.end)throw std::invalid_argument("overlapping moves");}
}
inline std::vector<SceneSample> compile_movie(const MovieIR& m){
 validate(m); auto moves=m.moves;
 std::stable_sort(moves.begin(),moves.end(),[](auto& a,auto& b){return a.begin<b.begin;});
 std::vector<SceneSample> out;out.reserve(m.ticks+1);
 for(unsigned t=0;t<=m.ticks;++t){
 SceneSample f{}; Vec3 lo{1e20,1e20,1e20},hi{-1e20,-1e20,-1e20};
 for(auto& a:m.actors){Vec3 p=a.start;double gait=0;
 for(auto& x:moves){if(x.actor!=a.id||t<x.begin)continue;
 if(t>=x.end){p=x.destination;continue;}
 double u=double(t-x.begin)/(x.end-x.begin);
 p={p.x+(x.destination.x-p.x)*u,p.y+(x.destination.y-p.y)*u,p.z+(x.destination.z-p.z)*u};
 gait=0.45*std::sin(double(t-x.begin)/m.fps*12);break;}
 f.actors.push_back({a.id,p,gait});
 lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
 }
 f.target={(lo.x+hi.x)/2,(lo.y+hi.y)/2+0.9,(lo.z+hi.z)/2};
 f.camera={f.target.x,f.target.y+2,hi.z+std::max(4.0,hi.x-lo.x+2)};
 out.push_back(std::move(f));
 }return out;
}
}
