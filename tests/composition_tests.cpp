#include "composition.hpp"
#include <cmath>
int main(){
 using namespace cineforge;
 Vec3 c{0,1.1,5},t{0,1.1,0};
 std::vector<Prop> props={{PropKind::tree,{0,0,3},1}};
 auto chosen=compose_camera(c,t,props);
 if(obstruction_score(chosen,t,props)>=obstruction_score(c,t,props)||chosen.z<0)return 1;
 if(distance_squared(compose_camera(c,t,{}),c)!=0)return 2;
 // Stage obstacle discs also repair line-of-sight and camera penetration.
 std::vector<NavObstacle> obstacles={{{0,0,2.5},1.2}};
 auto clear=compose_camera(c,t,{},obstacles);
 if(obstruction_score(clear,t,{},obstacles)>=obstruction_score(c,t,{},obstacles))return 3;
 if((clear.z-t.z)*(c.z-t.z)<0)return 4;
 if(obstruction_score(c,t,{},obstacles)<=obstruction_score(c,t,{},{}))return 5;
 // A camera placed inside an obstacle footprint is strongly penalized.
 Vec3 inside{0,1.1,2.5};
 if(obstruction_score(inside,t,{},obstacles)<100)return 6;
 // Temporal camera stabilization smooths jitter inside a shot and preserves cuts.
 std::vector<SceneSample> frames(7);
 for(int i=0;i<7;++i){frames[i].camera={double(i%2==0?0:2),1.0,5.0};frames[i].target=t;}
 frames[3].camera={5,1,5};
 std::vector<ShotIR> shots={{0,4,"wide","",0},{4,7,"wide","",0}};
 auto original_frames=frames;
 stabilize_cameras(frames,shots,2);
 if(!std::isfinite(frames[0].camera.x)||std::abs(frames[0].camera.x-frames[1].camera.x)>1.5)return 7;
 if(frames[3].camera.x>=4.9)return 8;
 if(std::abs(frames[5].camera.x-frames[6].camera.x)>1.5)return 9;
 auto again=original_frames;stabilize_cameras(again,shots,2);
 for(size_t i=0;i<frames.size();++i)if(frames[i].camera.x!=again[i].camera.x)return 10;
 try{stabilize_cameras(frames,{{0,8,"wide","",0}},2);return 11;}catch(const std::invalid_argument&){}
 try{stabilize_cameras(frames,shots,9);return 12;}catch(const std::invalid_argument&){}
 // Actor-aware close-up repair: another visible actor blocking the line is avoided;
 // the shot subject and hidden actors are ignored, and camera penetration is penalized.
 std::vector<ActorSample> occluders(1);
 occluders[0].id="blocker";occluders[0].visible=true;occluders[0].position={0,0,1.5};
 Vec3 subject_camera{0,1.6,3.0},subject_target{0,1.55,0};
 auto actor_clear=compose_camera(subject_camera,subject_target,{}, {}, occluders, "");
 if(actor_obstruction_score(actor_clear,subject_target,occluders,"")>=actor_obstruction_score(subject_camera,subject_target,occluders,"")||actor_clear.z<0)return 13;
 auto ignored=compose_camera(subject_camera,subject_target,{}, {}, occluders, "blocker");
 if(distance_squared(ignored,subject_camera)!=0)return 14;
 occluders[0].visible=false;
 auto hidden=compose_camera(subject_camera,subject_target,{}, {}, occluders, "");
 if(distance_squared(hidden,subject_camera)!=0)return 15;
 Vec3 inside_actor{0,1.0,1.5};
 occluders[0].visible=true;
 if(actor_obstruction_score(inside_actor,subject_target,occluders,"")<100)return 16;
 return 0;
}
