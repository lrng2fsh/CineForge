#include "choreography.hpp"
int main(){
 auto f=cineforge::encounter(6,1.4,4,30);
 if(f.size()!=121)return 1;
 for(auto x:f)if(x.b.x-x.a.x<1.399999||x.camera.z<4)return 2;
 if(std::abs(f.back().b.x-f.back().a.x-1.4)>1e-9||f.back().gait_a!=0)return 3;
 return 0;
}
