#include "capabilities.hpp"
int main(){
 using namespace cineforge;
 auto r=default_capabilities();MovieIR m;m.actors={{"a",{0,0,0}}};
 r.add("custom_move",[](const ActionIR& a,MovieIR& m){m.moves.push_back({a.actor,a.begin,a.end,a.destination});});
 r.expand({"custom_move","a",0,30,{2,0,0}},m);
 auto names=r.names();
 if(compile_movie(m).back().actors[0].position.x!=2||names.size()!=18||
    std::find(names.begin(),names.end(),"enter")==names.end()||std::find(names.begin(),names.end(),"exit")==names.end()||
    std::find(names.begin(),names.end(),"nod")==names.end()||std::find(names.begin(),names.end(),"shake")==names.end())return 1;
 r.expand({"face","a",30,60,{1.5,0,0}},m);
 r.expand({"wave","a",30,60,{0,0,0}},m);
 auto frames=compile_movie(m);
 if(frames[45].actors[0].yaw!=1.5||frames[45].actors[0].wave<0.8||frames[60].actors[0].wave!=0)return 3;
 try{r.expand({"unknown","a",0,30,{0,0,0}},m);return 2;}catch(const std::invalid_argument&){}
 return 0;
}
