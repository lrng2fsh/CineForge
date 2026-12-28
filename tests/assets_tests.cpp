#include "assets.hpp"
int main(){
 using namespace cineforge;
 CharacterRecipe r;auto a=character_asset(r);r.build=1.2;r.shirt={1,0,0};auto b=character_asset(r);
 if(a.size()!=7||b[1].geometry.size.x<=a[1].geometry.size.x||b[1].color.r!=1||a[0].role!="head")return 1;
 if(prop_asset("chair",1,{1,1,1}).size()!=6||prop_asset("table",1,{1,1,1}).size()!=5||prop_asset("house",1,{1,1,1}).size()!=4)return 2;
 auto castle=prop_asset("castle",1,{0.6,0.6,0.65});
 auto dragon=prop_asset("dragon",1,{0.25,0.58,0.3});
 if(prop_asset("fence",1,{0.5,0.4,0.25}).size()!=4||prop_asset("well",1,{0.55,0.55,0.58}).size()!=9||prop_asset("lamp",1,{1,0.8,0.3}).size()!=3)return 6;
 if(castle.size()<40||dragon.size()<25||castle.size()!=prop_asset("castle",1,{0.6,0.6,0.65}).size())return 4;
 if(dragon.size()!=prop_asset("dragon",1,{0.25,0.58,0.3}).size())return 4;
 for(auto& part:castle)if(part.geometry.size.x<=0||part.geometry.size.y<=0||part.geometry.size.z<=0||!valid_color(part.color))return 5;
 for(auto& part:dragon)if(part.geometry.size.x<=0||part.geometry.size.y<=0||part.geometry.size.z<=0||!valid_color(part.color))return 5;
 try{prop_asset("unknown",1,{1,1,1});return 3;}catch(const std::invalid_argument&){}
 return 0;
}
