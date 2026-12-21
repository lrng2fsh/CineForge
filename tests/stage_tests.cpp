#include "text_director.hpp"
#include <iostream>
using namespace cineforge;
static void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
template<class F> void rejects(F f){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error("invalid world accepted");}
static bool equal(const Stage& a,const Stage& b){
 if(a.parts.size()!=b.parts.size()||a.props.size()!=b.props.size()||a.obstacles.size()!=b.obstacles.size()||a.lights.size()!=b.lights.size())return false;
 auto eq=[](Vec3 x,Vec3 y){return x.x==y.x&&x.y==y.y&&x.z==y.z;};
 auto colors=[](Color x,Color y){return x.r==y.r&&x.g==y.g&&x.b==y.b;};
 for(size_t i=0;i<a.parts.size();++i){auto& x=a.parts[i];auto& y=b.parts[i];if(!eq(x.geometry.center,y.geometry.center)||!eq(x.geometry.size,y.geometry.size)||!colors(x.color,y.color)||x.surface!=y.surface)return false;}
 for(size_t i=0;i<a.props.size();++i){auto& x=a.props[i];auto& y=b.props[i];if(x.kind!=y.kind||!eq(x.position,y.position)||x.scale!=y.scale)return false;}
 for(size_t i=0;i<a.obstacles.size();++i)if(!eq(a.obstacles[i].center,b.obstacles[i].center)||a.obstacles[i].radius!=b.obstacles[i].radius)return false;
 for(size_t i=0;i<a.lights.size();++i)if(!eq(a.lights[i].position,b.lights[i].position)||!colors(a.lights[i].color,b.lights[i].color)||a.lights[i].energy!=b.lights[i].energy||a.lights[i].range!=b.lights[i].range)return false;
 return true;
}
int main(){
 for(auto biome:{"forest","village","mountain","river","interior","desert"}){
  for(auto seed:{0u,42u,991u,4294967295u}){
   WorldRecipe recipe{biome,seed,"dusk",true};
   auto stage=generate_stage(recipe);
   check(!stage.parts.empty()&&stage.parts.size()<128&&stage.obstacles.size()<256,"stage budget");
   check(equal(stage,generate_stage(recipe)),"deterministic geometry");
   recipe.time="night";recipe.fog=false;
   check(equal(stage,generate_stage(recipe)),"lighting must not alter geometry");
   check(Navigator(stage.obstacles).clear({-6,0,0},{6,0,0}),"central corridor clearance");
   for(auto& p:stage.parts)check(finite(p.geometry.center)&&finite(p.geometry.size)&&p.geometry.size.x>0&&p.geometry.size.y>0&&p.geometry.size.z>0&&valid_color(p.color),"valid geometry");
  }
 }
 auto original=generate_world(42,32,8.0);auto legacy=generate_stage({});
 check(legacy.props.size()==original.size()&&legacy.parts.size()==1,"legacy forest budget");
 for(size_t i=0;i<original.size();++i)check(legacy.props[i].position.x==original[i].position.x&&legacy.props[i].position.z==original[i].position.z&&legacy.props[i].kind==original[i].kind&&legacy.props[i].scale==original[i].scale,"legacy forest unchanged");
 auto village=generate_stage({"village",123,"night",false});
 check(village.lights.size()==2&&!Navigator(village.obstacles).clear({-2.4,0,-6},{-2.4,0,-6}),"village house obstacle and torches");
 check(!equal(village,generate_stage({"village",456,"night",false})),"distinct village seed");
 auto river=generate_stage({"river",123,"day",false});
 check(!Navigator(river.obstacles).clear({1,0,-2},{1,0,-7}),"river not walkable");
 auto inside=generate_stage({"interior",123,"day",false});
 check(!Navigator(inside.obstacles).clear({0,0,-5.5},{0,0,-5.5}),"interior wall not walkable");
 auto desert=generate_stage({"desert",123,"dusk",false});
 check(desert.parts.size()>10&&!equal(desert,generate_stage({"desert",456,"dusk",false})),"desert stage and seed variation");
 check(Navigator(desert.obstacles).clear({-6,0,0},{6,0,0}),"desert corridor clearance");
 auto story=plan_text("Scene in village named haven at dusk. Hero walks left. Next scene. Hero waits. Scene in river at dawn with fog. Hero waves. Scene in village named haven at night. Hero says \"Home!\".",12);
 check(story.scenes.size()==4,"location scene count");
 auto& a=story.scenes[0];auto& b=story.scenes[1];auto& c=story.scenes[2];auto& d=story.scenes[3];
 check(a.location=="haven"&&b.location=="haven"&&d.location=="haven"&&a.world.seed==d.world.seed,"location persistence");
 check(a.world.time=="dusk"&&b.world.time=="dusk"&&d.world.time=="night"&&c.world.fog,"lighting settings");
 check(b.movie.actors[0].start.x==-1.5&&c.movie.actors[0].start.x==0&&d.movie.actors[0].start.x==-1.5,"scene transition positions");
 check(equal(generate_stage(a.world),generate_stage(d.world)),"revisit geometry");
 check(story_json(story).find("\"biome\":\"river\"")!=std::string::npos,"world serialization");
 // Weather is validated and serialized without changing geometry.
 auto rain=plan_text("Scene in forest at night with rain. Hero waves.",5);
 check(rain.scenes[0].world.weather=="rain"&&story_json(rain).find("\"weather\":\"rain\"")!=std::string::npos,"rain weather planning");
 auto mixed=plan_text("Scene in river at dawn with fog snow. Hero waits.",5);
 check(mixed.scenes[0].world.weather=="snow"&&mixed.scenes[0].world.fog,"combined fog/snow weather");
 try{WorldRecipe bad{"forest",42,"day",false,"hail"};validate_world(bad);return 4;}catch(const std::invalid_argument&){}
 check(equal(generate_stage({"forest",42,"day",false,"rain"}),generate_stage({"forest",42,"day",false,"clear"})),"weather must not alter geometry");
 unsigned frames=0;for(auto& scene:story.scenes)frames+=scene.movie.ticks+1;
 check(frames==360,"frame budget");
 rejects([]{plan_text("Scene in planet. Hero waves.",5);});
 rejects([]{plan_text("Scene in forest at midnight. Hero waves.",5);});
 rejects([]{plan_text("Scene in village named haven. Hero waits. Scene in river named haven. Hero waits.",5);});
 rejects([]{plan_text("Scene in river with hail. Hero waves.",5);});
 std::cout<<"stage tests passed\n";
}
