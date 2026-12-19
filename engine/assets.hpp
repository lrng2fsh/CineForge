#pragma once
#include "core.hpp"
#include <string>
#include <stdexcept>
#include <cmath>
namespace cineforge {
struct Color { double r,g,b; };
struct AssetPart { std::string role; Block geometry; Color color; };
struct CharacterRecipe { double height=1.8,build=1; Color skin{0.65,0.45,0.32},shirt{0.2,0.4,0.8},pants{0.2,0.2,0.25},hair{0.15,0.1,0.06}; };
inline bool valid_color(Color c){return c.r>=0&&c.r<=1&&c.g>=0&&c.g<=1&&c.b>=0&&c.b<=1;}
inline std::vector<AssetPart> character_asset(CharacterRecipe r){
 if(!std::isfinite(r.height)||r.height<0.5||r.height>3||!std::isfinite(r.build)||r.build<0.7||r.build>1.3||!valid_color(r.skin)||!valid_color(r.shirt)||!valid_color(r.pants)||!valid_color(r.hair))throw std::invalid_argument("character recipe");
 auto blocks=humanoid(r.height);
 const char* roles[]={"head","torso","left_arm","right_arm","left_leg","right_leg"};
 Color colors[]={r.skin,r.shirt,r.shirt,r.shirt,r.pants,r.pants};
 std::vector<AssetPart> out;
 for(size_t i=0;i<blocks.size();++i){blocks[i].center.x*=r.build;blocks[i].size.x*=r.build;out.push_back({roles[i],blocks[i],colors[i]});}
 out.push_back({"hair",{{0,r.height*0.98,0},{r.height*0.31*r.build,r.height*0.08,r.height*0.31}},r.hair});
 return out;
}
inline std::vector<AssetPart> prop_asset(const std::string& kind,double s,Color color){
 if(!std::isfinite(s)||s<0.1||s>20||!valid_color(color))throw std::invalid_argument("prop recipe");
 std::vector<AssetPart> out;
 auto add=[&](std::string role,Vec3 p,Vec3 d){out.push_back({role,{{p.x*s,p.y*s,p.z*s},{d.x*s,d.y*s,d.z*s}},color});};
 if(kind=="table"||kind=="chair"){
 double h=kind=="table"?0.8:0.45,w=kind=="table"?1.4:0.5;
 add("surface",{0,h,0},{w,0.1,w});
 for(double x:{-1.,1.})for(double z:{-1.,1.})add("leg",{x*w*0.4,h/2,z*w*0.4},{0.08,h,0.08});
 if(kind=="chair")add("back",{0,h+0.25,-w*0.45},{w,0.5,0.08});
 }else if(kind=="house"){
 add("left_wall",{-1,1,0},{0.15,2,2});add("right_wall",{1,1,0},{0.15,2,2});add("back_wall",{0,1,-1},{2,2,0.15});add("roof",{0,2.1,0},{2.3,0.2,2.3});
 }else throw std::invalid_argument("unknown asset");
 return out;
}
}
