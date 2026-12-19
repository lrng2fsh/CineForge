#pragma once
#include "assets.hpp"
#include <random>
#include <algorithm>
namespace cineforge {
struct LayoutRequest { std::string kind; double scale; Color color; };
struct LayoutItem { LayoutRequest asset; Vec3 position; double radius; };
inline std::vector<LayoutItem> layout_set(const std::vector<LayoutRequest>& requests,unsigned seed,double extent){
 if(requests.size()>128||!std::isfinite(extent)||extent<4||extent>100)throw std::invalid_argument("layout bounds");
 std::mt19937 rng(seed);
 auto unit=[&](){return double(rng())/4294967296.0;};
 std::vector<LayoutItem> out;
 for(auto& request:requests){
 auto parts=prop_asset(request.kind,request.scale,request.color);
 double radius=0;
 for(auto& p:parts){auto c=p.geometry.center,d=p.geometry.size;radius=std::max(radius,std::hypot(std::abs(c.x)+d.x/2,std::abs(c.z)+d.z/2));}
 bool placed=false;
 for(unsigned attempt=0;attempt<512;++attempt){
 Vec3 pos{(unit()*2-1)*extent,0,(unit()*2-1)*extent};
 if(std::abs(pos.x)+radius>extent||std::abs(pos.z)+radius>extent||std::abs(pos.z)<2+radius)continue;
 bool clear=true;
 for(auto& prior:out)if(std::hypot(pos.x-prior.position.x,pos.z-prior.position.z)<radius+prior.radius+0.3){clear=false;break;}
 if(clear){out.push_back({request,pos,radius});placed=true;break;}
 }
 if(!placed)throw std::invalid_argument("layout capacity");
 }
 return out;
}
}
