#include "layout.hpp"
int main(){
 using namespace cineforge;
 std::vector<LayoutRequest> req={{"house",1,{1,1,1}},{"table",1,{1,1,1}},{"chair",1,{1,1,1}}};
 auto a=layout_set(req,42,12),b=layout_set(req,42,12);
 if(a.size()!=3||b.size()!=3)return 1;
 for(size_t i=0;i<a.size();++i){
 if(a[i].position.x!=b[i].position.x||a[i].position.z!=b[i].position.z||std::abs(a[i].position.z)<2+a[i].radius)return 2;
 for(size_t j=0;j<i;++j)if(std::hypot(a[i].position.x-a[j].position.x,a[i].position.z-a[j].position.z)<a[i].radius+a[j].radius+0.3)return 3;
 }
 try{layout_set({{"house",20,{1,1,1}}},42,4);return 4;}catch(const std::invalid_argument&){}
 return 0;
}
