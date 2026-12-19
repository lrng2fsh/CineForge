#include "capabilities.hpp"
int main(){
 using namespace cineforge;
 auto r=default_capabilities();MovieIR m;m.actors={{"a",{0,0,0}}};
 r.add("custom_move",[](const ActionIR& a,MovieIR& m){m.moves.push_back({a.actor,a.begin,a.end,a.destination});});
 r.expand({"custom_move","a",0,30,{2,0,0}},m);
 if(compile_movie(m).back().actors[0].position.x!=2||r.names().size()!=2)return 1;
 try{r.expand({"unknown","a",0,30,{0,0,0}},m);return 2;}catch(const std::invalid_argument&){}
 return 0;
}
