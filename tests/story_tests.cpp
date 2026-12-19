#include "story.hpp"
int main(){
 using namespace cineforge;
 StoryScene a;a.id="arrival";a.location="park";a.movie.ticks=30;a.movie.actors={{"hero",{0,0,0}}};a.movie.moves={{"hero",0,30,{2,0,0}}};a.objects={{"parcel",{0,0,0}}};a.events={{0,"pickup","parcel","hero",""},{30,"drop","parcel","hero",""}};
 StoryScene b=a;b.id="departure";b.movie.moves.clear();b.events.clear();
 StoryScene c=b;c.id="home";c.location="house";
 auto clips=compile_story({a,b,c});
 if(clips.size()!=3||clips[1].frames.front().actors[0].position.x!=2||clips[1].objects.front()[0].position.x!=2||clips[2].frames.front().actors[0].position.x!=0)return 1;
 try{compile_story({a,a});return 2;}catch(const std::invalid_argument&){}
 return 0;
}
