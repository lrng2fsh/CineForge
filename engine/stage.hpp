#pragma once
#include "navigation.hpp"
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace cineforge {
struct WorldRecipe {
 std::string biome="forest";
 std::uint32_t seed=42;
 std::string time="day";
 bool fog=false;
 std::string weather="clear";
};
struct StagePart { Block geometry; Color color; std::string surface; };
struct StageLight { Vec3 position; Color color; double energy,range; };
struct Stage {
 std::vector<StagePart> parts;
 std::vector<Prop> props;
 std::vector<NavObstacle> obstacles;
 std::vector<StageLight> lights;
};
inline const std::vector<std::string>& supported_biomes(){
 static const std::vector<std::string> values{"forest","village","mountain","river","desert","interior"};
 return values;
}
inline const std::vector<std::string>& supported_times(){
 static const std::vector<std::string> values{"day","dawn","dusk","night"};
 return values;
}
inline const std::vector<std::string>& supported_weather(){
 static const std::vector<std::string> values{"clear","rain","snow"};
 return values;
}
inline const std::vector<std::string>& supported_visual_styles(){
 static const std::vector<std::string> values{"voxel","lowpoly","cartoon","anime"};
 return values;
}
inline void validate_world(const WorldRecipe& r){
 auto contains=[](const std::vector<std::string>& values,const std::string& value){
  return std::find(values.begin(),values.end(),value)!=values.end();
 };
 if(!contains(supported_biomes(),r.biome))throw std::invalid_argument("unknown world biome");
 if(!contains(supported_times(),r.time))throw std::invalid_argument("unknown time of day");
 if(!contains(supported_weather(),r.weather))throw std::invalid_argument("unknown weather");
}
inline std::uint32_t location_seed(std::string_view id){
 if(id=="forest")return 42;
 std::uint32_t h=2166136261u;
 for(unsigned char c:id){h^=c;h*=16777619u;}
 return h;
}
inline Stage generate_stage(const WorldRecipe& recipe){
 validate_world(recipe);
 Stage out;
 std::mt19937 rng(recipe.seed);
 auto unit=[&](){return double(rng())/4294967296.0;};
 auto box=[&](Vec3 center,Vec3 size,Color rgb,std::string surface){
  out.parts.push_back({{center,size},rgb,std::move(surface)});
 };
 auto obstacle=[&](double x,double z,double radius){out.obstacles.push_back({{x,0,z},radius});};
 auto add_prop=[&](Prop p){out.obstacles.push_back(scenery_obstacle(p));out.props.push_back(p);};
 auto torch=[&](double x,double z){
  box({x,0.65,z},{0.13,1.3,0.13},{0.38,0.23,0.12},"wood");
  box({x,1.36,z},{0.26,0.17,0.26},{0.33,0.25,0.16},"stone");
  box({x,1.54,z},{0.17,0.22,0.17},{1.0,0.48,0.12},"flame");
  box({x,1.69,z},{0.08,0.13,0.08},{1.0,0.78,0.30},"flame");
  obstacle(x,z,0.20);out.lights.push_back({{x,1.65,z},{1,0.53,0.21},1.6,5.0});
 };
 bool indoor=recipe.biome=="interior",desert=recipe.biome=="desert";
 box({0,-0.1,0},{64,0.2,64},indoor?Color{0.44,0.29,0.17}:desert?Color{0.78,0.64,0.40}:Color{0.49,0.66,0.31},indoor?"wood":desert?"sand":"grass");
 if(recipe.biome=="forest"){
  for(auto p:generate_world(recipe.seed,32,8.0)){
   // Preserve the original default forest exactly; other seeds reserve clearance.
   if(recipe.seed!=42&&std::abs(p.position.z)<=scenery_obstacle(p).radius+0.95)continue;
   add_prop(p);
  }
 }else if(recipe.biome=="village"){
  box({0,0.009,0},{27,0.018,2.8},{0.62,0.47,0.31},"sand");
  for(double x:{-7.2,-2.4,2.4,7.2}){
   double z=-6.0,h=2.5+unit()*0.65;
   Color wall{0.63+unit()*0.16,0.48+unit()*0.17,0.30+unit()*0.13};
   Color roof{0.40+unit()*0.18,0.18+unit()*0.09,0.10+unit()*0.07};
   box({x,h/2,z},{3.4,h,3.2},wall,"wood");
   box({x,0.06,z},{3.6,0.12,3.4},{0.50,0.50,0.46},"stone");
   for(int i=0;i<4;++i)box({x,h+0.14+i*0.24,z},{3.9-i*0.78,0.28,3.7},roof,"wood");
   box({x,0.75,z+1.615},{0.64,1.5,0.04},{0.23,0.15,0.08},"wood");
   for(double dx:{-1.02,1.02}){
    box({x+dx,1.5,z+1.62},{0.69,0.72,0.06},{0.30,0.20,0.12},"wood");
    box({x+dx,1.5,z+1.66},{0.52,0.55,0.03},{0.63,0.79,0.89},"solid");
    box({x+dx,1.5,z+1.68},{0.06,0.55,0.03},{0.32,0.22,0.13},"wood");
   }
   obstacle(x,z,2.83);
  }
  torch(-4.5,-2.9);torch(4.5,-2.9);
  for(double x:{-9.0,9.0})add_prop({PropKind::tree,{x,0,-3.8},1.0});
 }else if(recipe.biome=="mountain"){
  for(int i=-3;i<=3;++i){
   double x=i*5.2+(unit()-0.5)*0.8,z=-14.0-unit()*4.0,scale=0.85+unit()*0.45;
   for(int layer=0;layer<5;++layer){
    double width=(9.0-layer*1.55)*scale;
    double y=(layer+0.5)*1.35*scale;
    Color c=layer==4?Color{0.88,0.91,0.94}:Color{0.43+layer*0.035,0.46+layer*0.035,0.47+layer*0.035};
    box({x,y,z},{width,1.35*scale,width},c,layer==4?"solid":"stone");
   }
   obstacle(x,z,6.4*scale);
  }
  for(auto p:generate_world(recipe.seed,15,8.0)){
   if(p.position.z>-3.4)continue;
   p.kind=PropKind::rock;add_prop(p);
  }
 }else if(desert){
  box({0,0.009,0},{27,0.018,2.8},{0.72,0.57,0.34},"sand");
  for(double x:{-7.0,0.0,7.0}){
   double z=-8.0-unit()*1.2;
   for(int layer=0;layer<3;++layer){
    double width=4.6-layer*1.0;
    box({x,0.55+layer*1.1,z},{width,1.1,width},
        {0.70+layer*0.05,0.48+layer*0.05,0.25+layer*0.04},"stone");
   }
   obstacle(x,z,3.1);
  }
  for(double x:{-8.2,8.2}){
   box({x,0.8,-4.4},{0.34,1.6,0.34},{0.20,0.48,0.24},"leaf");
   box({x-0.42,1.0,-4.4},{0.5,0.22,0.22},{0.20,0.48,0.24},"leaf");
   box({x+0.42,1.28,-4.4},{0.5,0.22,0.22},{0.20,0.48,0.24},"leaf");
   obstacle(x,-4.4,0.55);
  }
  for(auto p:generate_world(recipe.seed,10,8.0)){
   if(p.position.z>-4.0)continue;
   p.kind=PropKind::rock;add_prop(p);
  }
 }else if(recipe.biome=="river"){
  box({0,0.025,-5.1},{64,0.05,2.8},{0.18,0.48,0.69},"water");
  for(double z:{-3.45,-6.75})
   box({0,0.04,z},{64,0.08,0.55},{0.71,0.64,0.44},"sand");
  for(int i=0;i<22;++i){
   double x=(unit()*2-1)*22,z=-5.1+(unit()*2-1)*1.1;
   box({x,0.055,z},{0.4+unit()*1.0,0.012,0.07},{0.47,0.70,0.81},"solid");
  }
  // Overlapping conservative discs exclude the river from the walkable stage.
  for(int x=-12;x<=12;x+=2)obstacle(x,-5.1,1.75);
  for(double x:{-9.0,-5.0,1.5,6.0,10.0})add_prop({PropKind::tree,{x,0,-8.2},0.8+unit()*0.4});
 }else if(indoor){
  box({0,1.75,-5.5},{20,3.5,0.25},{0.57,0.39,0.23},"wood");
  for(double x:{-10.0,10.0})box({x,1.75,-1.0},{0.25,3.5,9.0},{0.56,0.37,0.22},"wood");
  for(double x:{-8.,-4.,0.,4.,8.}){
   box({x,1.75,-5.30},{0.24,3.5,0.24},{0.30,0.19,0.11},"wood");
   box({x,0.18,-5.27},{3.8,0.35,0.18},{0.43,0.29,0.17},"wood");
  }
  box({0,3.38,-5.23},{20,0.27,0.35},{0.30,0.19,0.11},"wood");
  for(double x:{-6.0,6.0}){
   box({x,2.0,-5.33},{1.8,1.2,0.08},{0.48,0.65,0.78},"solid");
   box({x,2.0,-5.25},{0.12,1.2,0.06},{0.32,0.22,0.13},"wood");
   box({x,2.0,-5.25},{1.8,0.12,0.06},{0.32,0.22,0.13},"wood");
  }
  for(int x=-10;x<=10;x+=2)obstacle(x,-5.5,1.15);
  for(double x:{-10.0,10.0})for(int z=-5;z<=3;z+=2)obstacle(x,z,1.15);
  for(double x:{-6.0,6.0}){
   for(auto& part:prop_asset("table",1.1,{0.39,0.24,0.12})){
    auto center=part.geometry.center;center.x+=x;center.z-=3.2;
    box(center,part.geometry.size,part.color,"wood");
   }
   obstacle(x,-3.2,1.2);
  }
  torch(-3.0,-4.3);torch(3.0,-4.3);
 }
 return out;
}
}
