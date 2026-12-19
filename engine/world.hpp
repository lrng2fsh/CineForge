#pragma once
#include "core.hpp"
#include <random>
#include <stdexcept>
#include <cmath>
namespace cineforge {
enum class PropKind { tree, rock };
struct Prop { PropKind kind; Vec3 position; double scale; };
inline std::vector<Prop> generate_world(unsigned seed, unsigned count, double extent) {
 if(count>10000 || !std::isfinite(extent) || extent<4 || extent>10000) throw std::invalid_argument("world bounds");
 std::mt19937 rng(seed);
 auto unit=[&](){return double(rng())/4294967296.0;};
 std::vector<Prop> out; out.reserve(count);
 for(unsigned i=0;i<count;++i){
 double x=(unit()*2-1)*extent;
 double z=(unit()*2-1)*extent;
 // Reserve a central corridor for actor movement.
 z=(z<0?-1:1)*(2+std::abs(z)*(extent-2)/extent);
 auto kind=unit()<0.65?PropKind::tree:PropKind::rock;
 out.push_back({kind,{x,0,z},0.6+unit()*0.8});
 }
 return out;
}
}
