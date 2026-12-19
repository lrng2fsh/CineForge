#include <algorithm>
#include "core.hpp"
#include <cmath>
#include <stdexcept>
#include <numbers>
namespace cineforge {
std::vector<Block> humanoid(double h) {
if(!std::isfinite(h)||h<=0) throw std::invalid_argument("height");
std::vector<Block> b={{{0,.85,0},{.3,.3,.3}},{{0,.55,0},{.35,.3,.2}},{{-.25,.55,0},{.15,.3,.15}},{{.25,.55,0},{.15,.3,.15}},{{-.1,.2,0},{.15,.4,.15}},{{.1,.2,0},{.15,.4,.15}}};
for(auto& v:b){v.center={v.center.x*h,v.center.y*h,v.center.z*h};v.size={v.size.x*h,v.size.y*h,v.size.z*h};}return b;}
std::vector<Frame> walk(Vec3 a,Vec3 b,double s,unsigned fps){if(!std::isfinite(s)||s<=0||fps==0||s*fps>1000000)throw std::invalid_argument("timeline");auto n=static_cast<unsigned>(std::ceil(s*fps));std::vector<Frame> out;out.reserve(n+1);for(unsigned i=0;i<=n;++i){double t=std::min(s,double(i)/fps),u=t/s;out.push_back({t,{a.x+(b.x-a.x)*u,a.y+(b.y-a.y)*u,a.z+(b.z-a.z)*u},.5*std::sin(4*std::numbers::pi*t)});}return out;}
}
