#include "director.hpp"
#include <iostream>
int main(){try{
 using namespace cineforge;
 MovieIR m;m.actors={{"a",{0,0,0}},{"b",{1,0,0}}};
 auto s=plan_shots(m,{{30,60,"a"},{60,90,"b"}});
 if(s.size()!=5||s.front().begin!=0||s.back().end!=121||s[1].actor!="a"||s[2].actor!="b"||s[3].kind!="reaction")return 1;
 for(size_t i=1;i<s.size();++i)if(s[i-1].end!=s[i].begin)return 2;
 auto f=compile_movie(m);direct_shots(f,s);
 // Action-aware shot scoring produces focused coverage with priority and blends.
 MovieIR action;action.ticks=179;action.actors={{"a",{0,0,0}},{"b",{1.5,0,0}}};
 action.poses={{"a","wave",0,60,{0,0,0}},{"b","expression",20,80,{1,0,0},"happy"},{"a","nod",100,150,{1,0,0}}};
 action.air={{"b","fall",150,174}};
 auto candidates=score_action_shots(action);
 if(candidates.size()!=4)return 3;
 if(candidates.front().kind!="reaction"&&candidates.front().actor!="b")return 4;
 if(candidates.front().score<candidates[1].score)return 5;
 auto plan=plan_shots(action,{});
 if(plan.empty()||plan.front().begin!=0||plan.back().end!=180)return 6;
 unsigned covered=0;bool closeB=false,mediumA=false,reactionB=false;
 for(auto& shot:plan){
  if(shot.begin!=covered||shot.begin>=shot.end)return 7;
  covered=shot.end;
  if(shot.kind=="close"&&shot.actor=="b"&&shot.begin<=20&&shot.end>=80)closeB=true;
  if(shot.kind=="medium"&&shot.actor=="a"&&shot.begin<=0&&shot.end>=10)mediumA=true;
  if(shot.kind=="reaction"&&shot.actor=="b"&&shot.begin>=150)reactionB=true;
  if(shot.kind!="wide"&&shot.begin<10&&shot.end>20&&shot.actor=="a")return 8;
 }
 if(covered!=180||!closeB||!mediumA||!reactionB)return 9;
 auto actionFrames=compile_movie(action);direct_shots(actionFrames,plan);
 // Auto-planned focused cuts between different subjects are hard cuts, avoiding
 // camera sweeps through actors during close-up transitions.
 for(size_t i=1;i<plan.size();++i){
  if(plan[i].kind!="wide"&&plan[i-1].kind!="wide"&&plan[i].actor!=plan[i-1].actor&&plan[i].blend!=0)return 21;
 }
 // Combat forces wide coverage even when overlapping a pose candidate.
 MovieIR combat;combat.ticks=100;combat.actors={{"a",{0,0,0}},{"b",{1.0,0,0}}};
 combat.combat={{"strike","a","b",20,50}};
 auto combatPlan=plan_shots(combat,{});
 covered=0;
 for(auto& shot:combatPlan){
  if(shot.begin!=covered)return 10;covered=shot.end;
  if(shot.kind!="wide"&&shot.begin<50&&shot.end>20)return 11;
 }
 if(covered!=101)return 12;
 return 0;
 }catch(const std::exception& e){std::cerr<<"director tests failed: "<<e.what()<<'\n';return 20;}
}
