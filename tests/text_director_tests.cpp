#include "text_director.hpp"
#include "story_document.hpp"
#include <iostream>
#include <stdexcept>

using namespace cineforge;
void check(bool good,const char* reason){if(!good)throw std::runtime_error(reason);}
template<class F> void rejects(F f){try{f();}catch(const std::invalid_argument&){return;}throw std::runtime_error("invalid prompt accepted");}
int main(){try{
 auto a=plan_text("A hero meets a zombie. The hero says \"Stay back!\". The zombie says \"Grrrr!\". Next scene. The hero waves.",12);
 check(a.scenes.size()==2,"scene count");
 check(a.appearances.at("zombie").skin.g>a.appearances.at("zombie").skin.r,"zombie color");
 unsigned frames=0;
 for(auto& s:a.scenes){frames+=s.movie.ticks+1;validate(s.movie);}
 check(frames==360,"duration");
 auto first=compile_movie(a.scenes.front().movie),second=compile_movie(a.scenes.back().movie);
 check(planar_distance(first.back().actors[0].position,second.front().actors[0].position)<1e-9,"position continuity");
 check(first.back().actors[0].yaw==second.front().actors[0].yaw,"yaw continuity");
 check(a.scenes[0].dialogue[0].text=="Stay back!","literal dialogue");
 auto b=plan_text("A villager named Ada. A traveler named Ben. Ada says \"Hi Ben. Welcome!\". Ben waves. Ada walks left.",8);
 check(b.appearances.contains("ada")&&b.appearances.contains("ben"),"named actors");
 check(b.scenes[0].dialogue[0].text=="Hi Ben. Welcome!","punctuation");
 auto c=plan_text("Sam walks left. Sam faces Lee. Lee says \"Hello\\friend\". Sam waits.",9);
 check(story_json(c).find("Hello\\\\friend")!=std::string::npos,"JSON escaping");
 check(story_json(a)==story_json(plan_text("A hero meets a zombie. The hero says \"Stay back!\". The zombie says \"Grrrr!\". Next scene. The hero waves.",12)),"determinism");
 rejects([]{plan_text("A hero fights a zombie.",10);});
 rejects([]{plan_text("Alex says \"hi",10);});
 rejects([]{plan_text("Alex waves. Next scene.",10);});
 rejects([]{plan_text("Alex faces Alex.",10);});
 rejects([]{plan_text("A named A. B named B. C named C. A meets C.",10);});
 rejects([]{plan_text("Alex waves. Alex waits.",2);}); // two one-second beats plus boundary
 rejects([]{plan_text("Alex waves. Alex walks up.",10);});
 rejects([]{plan_text("Alex waves.",301);});
 // Revisiting a named location restores its last actor position and facing.
 auto revisit=plan_text("Scene in village named haven. Hero walks left. Scene in river. Hero walks right. Scene in village named haven. Hero waits.",12);
 check(revisit.scenes.size()==3,"revisit scene count");
 check(revisit.scenes[2].movie.actors[0].start.x==-1.5,"planner revisit position");
 auto revisitFrames=compile_movie(revisit.scenes[2].movie);
 check(revisitFrames.front().actors[0].yaw<-1.5,"planner revisit facing");
 // Persistent object grammar: declaration, pickup, handoff, drop and revisit state.
 auto objectStory=plan_text(R"(A hero named Ada. A villager named Ben. An object named box near Ada. Ada picks up box. Ada meets Ben. Ada gives box to Ben. Next scene. Ben drops box. Scene in river. Ada waves. Scene in forest. Ben waves.)",12);
 check(objectStory.scenes.size()==4,"object scene count");
 check(objectStory.scenes[0].objects.size()==1&&objectStory.scenes[0].object_events.size()==2,"object declaration and events");
 check(objectStory.scenes[0].object_events[0].kind=="pickup"&&objectStory.scenes[0].object_events[1].kind=="exchange"&&objectStory.scenes[0].object_events[1].recipient=="ben","object event kinds");
 check(objectStory.scenes[1].objects.size()==1&&objectStory.scenes[1].objects[0].owner=="ben"&&objectStory.scenes[1].object_events[0].kind=="drop","carried object drop");
 check(objectStory.scenes[2].objects.empty(),"object left behind omitted at another location");
 check(objectStory.scenes[2].movie.actors[0].start.x==-1.0&&objectStory.scenes[2].movie.actors[1].start.x==1.0,"new location resets positions");
 check(objectStory.scenes[3].objects.size()==1&&objectStory.scenes[3].objects[0].position.x==1.0,"planner dropped object revisit");
 check(std::abs(objectStory.scenes[3].movie.actors[0].start.x+0.2)<1e-9&&objectStory.scenes[3].movie.actors[1].start.x==1.0,"planner revisit cast positions");
 auto objectJson=story_json(objectStory);
 auto resolvedObject=parse_json(resolve_story_json(objectJson));
 check(std::abs(json_number(resolvedObject.at("scenes").items[3].at("objects").items[0].at("position").items[0],"x")-1.0)<1e-6,"resolver agrees with planner object revisit");
 check(std::abs(json_number(resolvedObject.at("scenes").items[3].at("actors").items[0].at("start").items[0],"x")+0.2)<1e-6,"resolver agrees with planner actor revisit");
 // Mid-scene cast presence: absence before enter, exit completion, revisit re-entry and resolver agreement.
 auto entryStory=plan_text(R"(Scene in village named haven. A hero named Ada. A villager named Ben. Ben waves. Ada enters left. Ada waves. Scene in river. Ada leaves left. Ben waves. Scene in village named haven. Ben waves. Ada enters left. Ada waves.)",12);
 check(entryStory.scenes.size()==3,"presence scene count");
 auto hasAction=[](const TextScene& scene,const std::string& kind,const std::string& actor,const std::string& target){
  return std::any_of(scene.actions.begin(),scene.actions.end(),[&](const ActionIR& a){return a.kind==kind&&a.actor==actor&&a.target==target;});
 };
 check(hasAction(entryStory.scenes[0],"enter","ada","left"),"planner enter action");
 check(hasAction(entryStory.scenes[1],"exit","ada","left"),"planner exit action");
 check(hasAction(entryStory.scenes[2],"enter","ada","left"),"planner revisit enter action");
 auto entryFrames0=compile_movie(entryStory.scenes[0].movie);
 check(!entryFrames0.front().actors[0].visible&&entryFrames0[50].actors[0].visible&&entryFrames0[50].actors[0].presence_x<0.0,"planner entry visibility");
 auto entryFrames1=compile_movie(entryStory.scenes[1].movie);
 check(entryFrames1.front().actors[0].visible&&entryFrames1[22].actors[0].presence_x<-0.5&&!entryFrames1.back().actors[0].visible,"planner exit visibility");
 auto entryFrames2=compile_movie(entryStory.scenes[2].movie);
 check(!entryFrames2.front().actors[0].visible&&entryFrames2[60].actors[0].visible&&entryFrames2[60].actors[0].presence_x<0.0,"planner revisit re-entry visibility");
 auto entryResolved=parse_json(resolve_story_json(story_json(entryStory)));
 check(entryResolved.at("scenes").items.size()==3&&entryResolved.at("scenes").items[2].at("actions").items.size()>0,"resolver accepted presence story");
 rejects([]{plan_text("A hero named Ada. Ada waves. Ada enters left.",8);});
 rejects([]{plan_text("A hero named Ada. Ada enters left. Ada enters right.",8);});
 rejects([]{plan_text("A hero named Ada. A villager named Ben. Ada enters left. Ben leaves. Ada faces Ben.",8);});
 rejects([]{plan_text("A hero named Ada. A villager named Ben. Ada leaves right. Ben waves.",8);});
 rejects([]{plan_text("A hero named Ada. Ada enters left. Ada leaves up.",8);});
 // Larger eight-actor cast, new desert world, and head-gesture grammar.
 auto crowd=plan_text(R"(Scene in desert named dunes at dusk. A hero named A1. A villager named B2. A guardian named C3. A messenger named D4. A warrior named E5. An explorer named F6. A villager named G7. A hero named H8. A1 nods. B2 shakes head. C3 waves. D4 looks happy. E5 faces G7. F6 waves. G7 nods. H8 waves.)",12);
 check(crowd.scenes.size()==1&&crowd.scenes[0].movie.actors.size()==8,"eight actor cast");
 check(crowd.scenes[0].world.biome=="desert"&&story_json(crowd).find("\"biome\":\"desert\"")!=std::string::npos,"desert world planning");
 check(hasAction(crowd.scenes[0],"nod","a1","")&&hasAction(crowd.scenes[0],"shake","b2",""),"gesture planner actions");
 for(size_t i=0;i<crowd.scenes[0].movie.actors.size();++i)for(size_t j=0;j<i;++j)
  check(std::abs(crowd.scenes[0].movie.actors[i].start.x-crowd.scenes[0].movie.actors[j].start.x)>0.9,"crowd spacing");
 check(compile_movie(crowd.scenes[0].movie).size()==360,"crowd frame budget");
 (void)parse_json(resolve_story_json(story_json(crowd)));
 rejects([]{plan_text("A hero named A1. A villager named B2. A guardian named C3. A messenger named D4. A warrior named E5. An explorer named F6. A villager named G7. A hero named H8. A hero named I9. A1 waves.",12);});
 rejects([]{plan_text("A hero named Ada. An object named box near Ada. An object named box near Ada. Ada waves.",8);});
 rejects([]{plan_text("A hero named Ada. Ada waves. An object named box near Ada. Ada picks up box.",8);});
 rejects([]{plan_text("A hero named Ada. An object named box near Ada. Ada waves. Scene in river. Ada drops box.",8);});
 rejects([]{plan_text("A hero named Ada. An object named box near Ada. Ada picks up box. Ada gives box to Ada.",8);});
 std::cout<<"text director tests passed\n";
 }catch(const std::exception& e){std::cerr<<"text director tests failed: "<<e.what()<<'\n';return 1;}
}
