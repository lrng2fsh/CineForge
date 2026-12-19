#include "assets.hpp"
int main(){
 using namespace cineforge;
 CharacterRecipe r;auto a=character_asset(r);r.build=1.2;r.shirt={1,0,0};auto b=character_asset(r);
 if(a.size()!=7||b[1].geometry.size.x<=a[1].geometry.size.x||b[1].color.r!=1||a[0].role!="head")return 1;
 if(prop_asset("chair",1,{1,1,1}).size()!=6||prop_asset("table",1,{1,1,1}).size()!=5||prop_asset("house",1,{1,1,1}).size()!=4)return 2;
 try{prop_asset("unknown",1,{1,1,1});return 3;}catch(const std::invalid_argument&){}
 return 0;
}
