#include "world.hpp"
#include <iostream>
int main(){
 auto a=cineforge::generate_world(42,100,12), b=cineforge::generate_world(42,100,12);
 if(a.size()!=100||b.size()!=100)return 1;
 for(size_t i=0;i<a.size();++i){
 if(a[i].position.x!=b[i].position.x||a[i].position.z!=b[i].position.z||a[i].kind!=b[i].kind||a[i].scale!=b[i].scale)return 2;
 if(std::abs(a[i].position.z)<2||std::abs(a[i].position.z)>12||std::abs(a[i].position.x)>12)return 3;
 }
 try{cineforge::generate_world(0,1,0);return 4;}catch(const std::invalid_argument&){}
 return 0;
}
