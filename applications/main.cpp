#include "core.hpp"
#include <iostream>
int main(){auto blocks=cineforge::humanoid(1.8);std::cout<<"blocks="<<blocks.size()<<'\n';for(auto f:cineforge::walk({0,0,0},{3,0,0},2,30))std::cout<<f.time<<','<<f.position.x<<','<<f.limb_angle<<'\n';}
