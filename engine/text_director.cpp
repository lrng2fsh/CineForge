#include "text_director.hpp"
#include <cctype>
#include <iomanip>
#include <locale>
#include <sstream>

namespace cineforge {
namespace {
std::string trim(std::string s) {
 auto a=s.find_first_not_of(" \r\n\t");
 if(a==std::string::npos)return {};
 return s.substr(a,s.find_last_not_of(" \r\n\t")-a+1);
}
std::string lower(std::string s){
 for(char& c:s)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
 return s;
}
std::string strip_script_markup(std::string line){
 auto a=line.find_first_not_of(" \t\r\n");
 if(a==std::string::npos)return {};
 line=line.substr(a,line.find_last_not_of(" \t\r\n")-a+1);
 if(line.starts_with("```")||line=="```")return {};
 for(bool changed=true;changed;){
  changed=false;
  if(line.starts_with("- ")||line.starts_with("* ")||line.starts_with("+ ")){line.erase(0,2);changed=true;}
  size_t digits=0;while(digits<line.size()&&std::isdigit(static_cast<unsigned char>(line[digits])))++digits;
  if(digits>0&&digits+1<line.size()&&(line[digits]=='.'||line[digits]==')')&&line[digits+1]==' '){
   line.erase(0,digits+2);changed=true;
  }
  line=trim(line);
  if(line.size()>=4&&line.starts_with("**")&&line.ends_with("**")){line=line.substr(2,line.size()-4);changed=true;}
  if(line.size()>=2&&line.front()=='`'&&line.back()=='`'){line=line.substr(1,line.size()-2);changed=true;}
 }
 return trim(line);
}
std::string strip_discourse(std::string part){
 static constexpr std::string_view prefixes[]={"then, ","then ","and, ","and ","first, ","first ","next, ","next ",
  "after that, ","after that ","finally, ","finally ","also, ","also ","lastly, ","lastly "};
 part=trim(part);
 for(bool changed=true;changed;){
  changed=false;
  auto low=lower(part);
  if(low.starts_with("next scene"))break;
  for(auto prefix:prefixes){
   if(low.starts_with(prefix)){
    part=trim(part.substr(prefix.size()));changed=true;break;
   }
  }
 }
 return part;
}
}
std::string normalize_action_script(std::string_view input){
 if(input.starts_with("\xef\xbb\xbf"))input.remove_prefix(3);
 if(input.size()>16003)throw std::invalid_argument("prompt/duration bounds (2-300 seconds)");
 std::string output;std::size_t pos=0;
 while(pos<=input.size()){
  auto end=input.find('\n',pos);
  auto line=input.substr(pos,end==std::string_view::npos?std::string_view::npos:end-pos);
  auto cleaned=strip_script_markup(std::string(line));
  if(!cleaned.empty()){
   // A single line may hold multiple bullet-free clauses; preserve the text.
   output+=cleaned;output+='\n';
  }
  if(end==std::string_view::npos)break;
  pos=end+1;
 }
 return output;
}
namespace {
std::vector<std::string> clauses(std::string_view p){
 auto normalized=normalize_action_script(p);
 std::vector<std::string> out; std::string part; bool quoted=false;
 auto flush=[&](){
  auto s=strip_discourse(part);
  if(!s.empty())out.push_back(std::move(s));
  part.clear();
 };
 for(std::size_t i=0;i<normalized.size();){
  char c=normalized[i];
  if(c=='"'){quoted=!quoted;part+=c;++i;continue;}
  if(!quoted){
   if(c=='.'||c==';'||c=='\n'||c=='!'||c=='?'||c==','){flush();++i;continue;}
   if(normalized.compare(i,5," and ")==0){flush();i+=5;continue;}
   if(normalized.compare(i,6," then ")==0){flush();i+=6;continue;}
  }
  part+=c;++i;
 }
 if(quoted)throw std::invalid_argument("unclosed dialogue quote");
 flush();
 if(out.empty()||out.size()>128)throw std::invalid_argument("expected 1-128 clauses");
 return out;
}
std::string actor_id(std::string raw){
 auto s=lower(trim(raw));
 for(auto article:{"a ","an ","the "})if(s.starts_with(article)){s.erase(0,std::char_traits<char>::length(article));break;}
 if(s.empty()||s.size()>32||!std::all_of(s.begin(),s.end(),[](char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_';}))
  throw std::invalid_argument("actor must be a single name or role: "+raw);
 return s;
}
struct Beat { std::string actor,verb,target,line,recipient; bool expression=false,creature=false; };
struct Cast { std::string id,role; };
struct DragonDecl { std::string id; Vec3 start; Color color; };
struct SceneObject { std::string id,near; };
struct SceneBeats { std::vector<Beat> beats; std::vector<SceneObject> objects; std::string location="forest"; WorldRecipe world; };
struct Parsed { std::vector<Cast> cast; std::vector<DragonDecl> dragons; std::vector<SceneBeats> scenes{1}; };
Parsed parse(std::string_view prompt){
 Parsed p;
 auto declare=[&](std::string id,std::string role){
  for(auto& a:p.cast)if(a.id==id){if(!role.empty()&&role!=a.role)throw std::invalid_argument("conflicting actor role: "+id);return;}
  if(p.cast.size()>=8)throw std::invalid_argument("local director supports at most eight actors");
  p.cast.push_back({id,role.empty()?id:role});
 };
 std::map<std::string,std::string> locations{{"forest","forest"}};
 std::set<std::string> declaredObjects;
 auto reference=[&](std::string s){auto id=actor_id(s);declare(id,{});return id;};
 for(auto& original:clauses(prompt)){
  auto s=lower(original);
  if(s=="next scene"){
   if(p.scenes.back().beats.empty())throw std::invalid_argument("empty scene");
   auto prior=p.scenes.back();prior.beats.clear();prior.objects.clear();p.scenes.push_back(std::move(prior));continue;
  }
  if(s.starts_with("scene in ")){
   std::istringstream input(s.substr(9));std::string biome,id,term,time="day",weather="clear";
   if(!(input>>biome))throw std::invalid_argument("scene needs a biome");
   id=biome;bool fog=false;
   if(input>>term){
    if(term=="named"){if(!(input>>id))throw std::invalid_argument("location name required");id=actor_id(id);if(!(input>>term))term.clear();}
    if(term=="at"){if(!(input>>time))throw std::invalid_argument("time required");if(!(input>>term))term.clear();}
    if(term=="with"){
     bool any=false;term.clear();
     while(input>>term){
      if(term=="fog"){fog=true;any=true;term.clear();}
      else if(term=="rain"||term=="snow"){weather=term;any=true;term.clear();}
      else break;
     }
     if(!any)throw std::invalid_argument("expected with fog, rain or snow");
    }
    if(!term.empty())throw std::invalid_argument("unexpected scene option");
   }
   WorldRecipe world{biome,location_seed(id),time,fog,weather};validate_world(world);
   auto [it,new_id]=locations.emplace(id,biome);
   if(!new_id&&it->second!=biome)throw std::invalid_argument("location biome cannot change: "+id);
   if(!p.scenes.back().beats.empty())p.scenes.emplace_back();
   else if(!p.scenes.back().objects.empty())throw std::invalid_argument("scene needs an action before changing location");
   p.scenes.back().location=id;p.scenes.back().world=world;continue;
  }
  if(s.starts_with("an object named ")){
   if(!p.scenes.back().beats.empty())throw std::invalid_argument("declare objects before scene actions");
   constexpr std::string_view prefix="an object named ";
   auto rest=s.substr(prefix.size());
   std::string id,near;
   if(auto at=rest.find(" near ");at!=std::string::npos){
    id=actor_id(rest.substr(0,at));
    near=reference(rest.substr(at+6));
   }else id=actor_id(rest);
   if(!declaredObjects.insert(id).second)throw std::invalid_argument("object already declared: "+id);
   p.scenes.back().objects.push_back({id,near});continue;
  }
  if(s.starts_with("a dragon named ")){
   if(p.scenes.size()!=1||!p.scenes[0].beats.empty())throw std::invalid_argument("declare named actors before the first action");
   constexpr std::string_view prefix="a dragon named ";
   auto id=actor_id(s.substr(prefix.size()));
   for(auto& a:p.cast)if(a.id==id)throw std::invalid_argument("conflicting creature name: "+id);
   for(auto& d:p.dragons)if(d.id==id)throw std::invalid_argument("dragon already declared: "+id);
   if(declaredObjects.count(id))throw std::invalid_argument("name already used by object: "+id);
   constexpr Color palette[]={{0.22,0.58,0.30},{0.72,0.24,0.22},{0.24,0.42,0.78},{0.60,0.34,0.75}};
   size_t index=p.dragons.size();
   Vec3 start{index%2==0?-3.8:3.8,2.3,-1.8};
   p.dragons.push_back({id,start,palette[index%4]});
   continue;
  }
  bool dragonClause=false;
  for(auto& d:p.dragons){
   auto prefix=d.id+" ";
   if(!s.starts_with(prefix))continue;
   auto tail=lower(s.substr(prefix.size()));
   Beat b;b.actor=d.id;b.creature=true;
   if(tail=="flies left"||tail=="flies to the left"){b.verb="fly";b.target="left";}
   else if(tail=="flies right"||tail=="flies to the right"){b.verb="fly";b.target="right";}
   else if(tail=="flies up"){b.verb="fly_up";}
   else if(tail=="breathes fire"){b.verb="breath";}
   else if(tail.starts_with("breathes fire at ")){b.verb="breath";b.target=reference(tail.substr(17));}
   else if(tail.starts_with("attacks ")){b.verb="attack";b.target=reference(tail.substr(8));}
   else if(tail.starts_with("faces ")){b.verb="face";b.target=reference(tail.substr(6));}
   else if(tail=="roars"){b.verb="roar";}
   else if(tail=="takes off"){b.verb="takeoff";}
   else if(tail=="lands"){b.verb="land";}
   else throw std::invalid_argument("unsupported dragon action: "+original);
   p.scenes.back().beats.push_back(std::move(b));
   dragonClause=true;break;
  }
  if(dragonClause)continue;
  if(auto named=s.find(" named ");named!=std::string::npos&&s.find('"')==std::string::npos){
   if(p.scenes.size()!=1||!p.scenes[0].beats.empty())throw std::invalid_argument("declare named actors before the first action");
   auto role=actor_id(s.substr(0,named)),id=actor_id(s.substr(named+7));
   declare(id,role);continue;
  }
  Beat b;
  bool recognized=false;
  for(auto verb:{" says "," approaches "," meets "," faces "," looks "," strikes "," blocks "," dodges "," draws "," walks "," runs "," jumps"," falls"," recovers"," waves"," waits"," nods"," shakes head"," shakes her head"," enters "," leaves "," picks up "," takes "," drops "," gives "}){
   auto at=s.find(verb);if(at==std::string::npos)continue;
   b.actor=reference(s.substr(0,at));b.verb=trim(verb);
   auto tail=trim(original.substr(at+std::char_traits<char>::length(verb)));
   if(b.verb=="says"){
    if(tail.size()<3||tail.front()!='"'||tail.back()!='"'||tail.substr(1,tail.size()-2).find('"')!=std::string::npos)
     throw std::invalid_argument("dialogue must be in double quotes");
    b.line=tail.substr(1,tail.size()-2);
    if(trim(b.line).empty()||b.line.size()>240)throw std::invalid_argument("dialogue length");
   }else if(b.verb=="approaches"||b.verb=="meets"||b.verb=="faces"||b.verb=="strikes"||b.verb=="blocks"||b.verb=="dodges"){
    b.target=reference(tail);
    if(b.target==b.actor)throw std::invalid_argument("actor cannot target itself");
   }else if(b.verb=="looks"){
    auto option=lower(tail);
    if(option.starts_with("at ")){
     b.target=reference(tail.substr(3));
     if(b.target==b.actor)throw std::invalid_argument("actor cannot target itself");
    }else{
     try{(void)expression_channel(option);}catch(const std::invalid_argument&){throw std::invalid_argument("looks requires at <actor> or an expression");}
     b.target=option;b.expression=true;
    }
   }else if(b.verb=="draws"){
    if(lower(tail)!="sword"&&lower(tail)!="a sword")throw std::invalid_argument("draws requires sword");
   }else if(b.verb=="walks"||b.verb=="runs"){
    b.target=lower(tail);
    if(b.target=="to the left")b.target="left";
    else if(b.target=="to the right")b.target="right";
    if(b.target!="left"&&b.target!="right")throw std::invalid_argument(b.verb+" requires left or right");
   }else if(b.verb=="nods"||b.verb=="shakes head"||b.verb=="shakes her head"){
    if(!tail.empty())throw std::invalid_argument("unexpected words after "+b.verb);
   }else if(b.verb=="enters"||b.verb=="leaves"){
    b.target=lower(tail);
    if(!b.target.empty()&&b.target!="left"&&b.target!="right")
     throw std::invalid_argument(b.verb+" accepts left, right or nothing");
   }else if(b.verb=="picks up"||b.verb=="takes"||b.verb=="drops"){
    b.target=actor_id(tail);
   }else if(b.verb=="gives"){
    auto lowerTail=lower(tail);
    auto to=lowerTail.find(" to ");
    if(to==std::string::npos)throw std::invalid_argument("gives requires <object> to <actor>");
    b.target=actor_id(lowerTail.substr(0,to));
    b.recipient=reference(tail.substr(to+4));
    if(b.recipient==b.actor)throw std::invalid_argument("actor cannot give to itself");
   }else if(!tail.empty())throw std::invalid_argument("unexpected words after "+b.verb);
   recognized=true;break;
  }
  if(!recognized)throw std::invalid_argument("unsupported clause: "+original);
  p.scenes.back().beats.push_back(std::move(b));
 }
 if(p.scenes.back().beats.empty())throw std::invalid_argument("story needs an action in every scene");
 return p;
}
CharacterRecipe appearance(const Cast& a,size_t i){
 CharacterRecipe r;
 constexpr Color palette[]={{0.18,0.35,0.85},{0.82,0.2,0.18},{0.65,0.43,0.15},{0.48,0.25,0.68},{0.2,0.6,0.55},
  {0.72,0.42,0.68},{0.30,0.55,0.72},{0.60,0.58,0.24}};
 r.shirt=palette[i%(sizeof(palette)/sizeof(palette[0]))];
 r.role=a.role;
 if(a.role=="zombie"){
  r.skin={0.26,0.62,0.27};r.shirt={0.24,0.36,0.23};r.pants={0.25,0.22,0.19};r.hair={0.16,0.24,0.11};r.build=1.08;r.voice="deep";
 }else if(a.role=="villager"){r.shirt={0.54,0.34,0.18};r.build=1.12;}
 else if(a.role=="guardian"){
  r.skin={0.60,0.46,0.36};r.shirt={0.22,0.33,0.55};r.pants={0.18,0.20,0.28};r.hair={0.12,0.10,0.08};
  r.build=1.08;r.height=1.84;r.voice="deep";r.accessories={"shoulder_pads","scarf"};
 }else if(a.role=="messenger"){
  r.shirt={0.86,0.52,0.16};r.pants={0.28,0.24,0.20};r.build=0.94;r.height=1.70;r.voice="clear";r.accessories={"scarf"};
 }else if(a.role=="warrior"){
  r.skin={0.64,0.46,0.34};r.shirt={0.55,0.18,0.16};r.pants={0.20,0.20,0.24};r.hair={0.22,0.16,0.10};
  r.build=1.10;r.height=1.86;r.voice="clear";r.accessories={"shoulder_pads"};
 }else if(a.role=="explorer"){
  r.skin={0.68,0.50,0.38};r.shirt={0.30,0.44,0.24};r.pants={0.35,0.28,0.18};r.hair={0.25,0.17,0.10};
  r.build=0.98;r.height=1.74;r.accessories={"hat","scarf","backpack"};
 }
 return r;
}
std::string quote(std::string_view s){
 std::ostringstream o;o<<'"';
 for(unsigned char c:s){
  if(c=='"'||c=='\\')o<<'\\'<<char(c);
  else if(c<32)o<<"\\u00"<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(c);
  else o<<char(c);
 }
 o<<'"';return o.str();
}
void vec(std::ostream& o,Vec3 v){o<<'['<<v.x<<','<<v.y<<','<<v.z<<']';}
void rgb(std::ostream& o,Color c){vec(o,{c.r,c.g,c.b});}
}
TextStory plan_text(std::string_view prompt,unsigned duration_seconds){
 if(prompt.empty()||prompt.size()>16000||duration_seconds<2||duration_seconds>300)throw std::invalid_argument("prompt/duration bounds (2-300 seconds)");
 auto p=parse(prompt);
 unsigned count=0;
 for(auto& s:p.scenes)count+=static_cast<unsigned>(s.beats.size());
 unsigned total=duration_seconds*30;
 if(total<30*count+static_cast<unsigned>(p.scenes.size()))throw std::invalid_argument("allow at least one second per action plus scene boundaries");
 unsigned available=total-static_cast<unsigned>(p.scenes.size()),remaining=available,beats_left=count;
 TextStory story;
 CharacterRegistry cast_registry;
 std::map<std::string,std::map<std::string,Vec3>> locationPositions;
 std::map<std::string,std::map<std::string,double>> locationYaws;
 std::map<std::string,bool> swords,downed;
 struct ObjectPlan { std::string id,owner,location; Vec3 position{0,0,0}; bool known=false; };
 std::map<std::string,ObjectPlan> objectStates;
 std::map<std::string,bool> present,presenceInitialized;
 std::map<std::string,int> actorHealth;
 std::map<std::string,std::map<std::string,Vec3>> locationDragonPositions;
 for(size_t i=0;i<p.cast.size();++i){
  auto& a=p.cast[i];
  cast_registry.add(a.id,appearance(a,i));
  swords[a.id]=false;downed[a.id]=false;present[a.id]=true;actorHealth[a.id]=2;
 }
 for(auto& spec:p.scenes)for(auto& beat:spec.beats){
  if(beat.verb!="enters"&&beat.verb!="leaves")continue;
  if(!presenceInitialized.count(beat.actor)){
   presenceInitialized[beat.actor]=true;
   present[beat.actor]=(beat.verb=="leaves");
  }
 }
 story.appearances=cast_registry.all();
 double spawnSpacing=p.cast.size()<=5?2.0:8.0/double(p.cast.size()-1);
 auto spawnX=[&](size_t i){return (double(i)-double(p.cast.size()-1)/2.0)*spawnSpacing;};
 for(auto& spec:p.scenes){
  TextScene scene;scene.location=spec.location;scene.world=spec.world;
  std::map<std::string,Vec3> dragonPositions;
  auto& locDragonPositions=locationDragonPositions[spec.location];
  for(auto& d:p.dragons){
   Vec3 start=locDragonPositions.count(d.id)?locDragonPositions.at(d.id):d.start;
   dragonPositions[d.id]=start;
   scene.creatures.push_back({d.id,start,d.color});
  }
  auto& locPositions=locationPositions[spec.location];
  auto& locYaws=locationYaws[spec.location];
  std::map<std::string,Vec3> positions;
  std::map<std::string,double> yaws;
  for(size_t i=0;i<p.cast.size();++i){
   auto& a=p.cast[i];
   if(locPositions.count(a.id)){positions[a.id]=locPositions.at(a.id);yaws[a.id]=locYaws.at(a.id);}
   else{positions[a.id]={spawnX(i),0,0};yaws[a.id]=0;}
  }
  std::set<std::string> sceneActive;
  for(auto& a:p.cast)if(present.at(a.id))sceneActive.insert(a.id);
  for(auto& beat:spec.beats)if(beat.verb=="enters")sceneActive.insert(beat.actor);
  Navigator nav(generate_stage(spec.world).obstacles);
  for(auto& a:p.cast)if(sceneActive.count(a.id))scene.movie.actors.push_back({a.id,positions.at(a.id),swords.at(a.id),a.role=="zombie",downed.at(a.id),a.role});
  std::set<std::string> sceneObjectIds;
  for(auto& decl:spec.objects){
   Vec3 pos{0,0.15,0};
   if(!decl.near.empty()){
    auto at=positions.at(decl.near);
    pos={at.x+0.65,0.15,at.z};
   }
   objectStates[decl.id]=ObjectPlan{decl.id,"",spec.location,pos,true};
   scene.objects.push_back({decl.id,pos,""});
   sceneObjectIds.insert(decl.id);
  }
  for(auto& [id,state]:objectStates){
   if(sceneObjectIds.count(id))continue;
   bool include=state.owner.empty()?state.location==spec.location:sceneActive.count(state.owner)>0;
   if(include){
    scene.objects.push_back({id,state.position,state.owner});
    sceneObjectIds.insert(id);
   }
  }
  auto registry=default_capabilities();
  unsigned cursor=0;
  auto action=[&](std::string kind,std::string actor,unsigned begin,unsigned end,Vec3 dest,std::string target={}){
   ActionIR a{std::move(kind),std::move(actor),begin,end,dest,std::move(target)};
   registry.expand(a,scene.movie);scene.actions.push_back(std::move(a));
  };
  auto face=[&](const std::string& actor,unsigned begin,unsigned end,double yaw){
   action("face",actor,begin,end,{yaw,0,0});yaws[actor]=yaw;
  };
  std::map<std::string,double> initial_yaws;
  for(auto& id:sceneActive)initial_yaws[id]=yaws.at(id);
  auto edgeSide=[&](const std::string& actor,const std::string& edge){
   if(edge=="left"||edge=="right")return edge;
   return positions.at(actor).x<=0.0?std::string("left"):std::string("right");
  };
  for(auto& beat:spec.beats){
   unsigned span=remaining/beats_left;remaining-=span;--beats_left;
   unsigned end=cursor+span;
   if(beat.creature){
    auto& dpos=dragonPositions.at(beat.actor);
    if(beat.verb=="fly"){
     Vec3 q=dpos;q.x+=beat.target=="left"?-2.5:2.5;
     if(std::abs(q.x)>7)throw std::invalid_argument("dragon flight exceeds stage");
     std::vector<Vec3> path;
     try{
      path=nav.route({dpos.x,0,dpos.z},{q.x,0,q.z});
     }catch(const std::invalid_argument& error){
      throw std::invalid_argument("dragon flight blocked by scenery: "+beat.actor+" ("+error.what()+")");
     }
     if(path.size()<=2){
      scene.creature_actions.push_back({beat.actor,"move",cursor,end,true,q});dpos=q;
     }else{
      unsigned segments=static_cast<unsigned>(path.size()-1),duration=end-cursor;
      if(duration<segments)throw std::invalid_argument("dragon flight has insufficient ticks");
      double total=0;for(size_t i=1;i<path.size();++i)total+=planar_distance(path[i-1],path[i]);
      unsigned previous=cursor;double cumulative=0;
      for(unsigned i=1;i<=segments;++i){
       cumulative+=planar_distance(path[i-1],path[i]);
       unsigned segEnd=i==segments?end:std::clamp(cursor+static_cast<unsigned>(std::round(duration*cumulative/total)),previous+1,end-(segments-i));
       Vec3 waypoint{path[i].x,dpos.y,path[i].z};
       scene.creature_actions.push_back({beat.actor,"move",previous,segEnd,true,waypoint});
       previous=segEnd;dpos=waypoint;
      }
     }
    }else if(beat.verb=="fly_up"){
     Vec3 q=dpos;q.y+=1.8;
     if(q.y>8)throw std::invalid_argument("dragon flight exceeds stage height");
     scene.creature_actions.push_back({beat.actor,"move",cursor,end,true,q});dpos=q;
    }else if(beat.verb=="breath")scene.creature_actions.push_back({beat.actor,"breath",cursor,end,false,{0,0,0},beat.target});
    else if(beat.verb=="attack"){
     if(beat.target==beat.actor)throw std::invalid_argument("dragon cannot attack itself");
     if(!present.count(beat.target)||!present.at(beat.target))throw std::invalid_argument("absent actor cannot be attacked: "+beat.target);
     if(downed.count(beat.target)&&downed.at(beat.target))throw std::invalid_argument("target already downed: "+beat.target);
     scene.creature_actions.push_back({beat.actor,"breath",cursor,end,false,{0,0,0},beat.target});
     auto& health=actorHealth[beat.target];
     if(health>0)--health;
     if(health<=0){
      action("fall",beat.target,cursor,std::min(end,cursor+30u),{0,0,0});
      downed[beat.target]=true;
     }else{
      action("expression",beat.target,cursor,std::min(end,cursor+60u),{1,0,0},"worried");
     }
    }
    else if(beat.verb=="face")scene.creature_actions.push_back({beat.actor,"face",cursor,end,false,{0,0,0},beat.target});
    else if(beat.verb=="roar")scene.creature_actions.push_back({beat.actor,"roar",cursor,end});
    else if(beat.verb=="takeoff")scene.creature_actions.push_back({beat.actor,"takeoff",cursor,end});
    else if(beat.verb=="land")scene.creature_actions.push_back({beat.actor,"land",cursor,end});
    cursor=end;continue;
   }
   auto& pos=positions.at(beat.actor);
   if(downed.at(beat.actor)&&beat.verb!="says"&&beat.verb!="waits"&&beat.verb!="recovers"&&beat.verb!="looks")
    throw std::invalid_argument("downed actor requires recovers before action: "+beat.actor);
   auto short_span=[&](unsigned cap){unsigned d=std::min(span,cap);return d<6?span:d;};
   auto checkSlide=[&](const std::string& edge){
    double to=pos.x+(edge=="left"?-4.0:4.0);
    for(auto& [id,other]:positions)if(id!=beat.actor&&present.at(id)){
     if(other.x>=std::min(pos.x,to)-0.5&&other.x<=std::max(pos.x,to)+0.5&&std::abs(other.z-pos.z)<0.6)
      throw std::invalid_argument("presence slide crosses another actor: "+id);
    }
   };
   if(beat.verb=="enters"){
    if(present.at(beat.actor))throw std::invalid_argument("actor already present: "+beat.actor);
    auto edge=edgeSide(beat.actor,beat.target);
    checkSlide(edge);
    double yaw=edge=="left"?1.5707963267948966:-1.5707963267948966;
    action("enter",beat.actor,cursor,end,{0,0,0},edge);
    face(beat.actor,cursor,end,yaw);
    present[beat.actor]=true;
    cursor=end;continue;
   }
   if(beat.verb=="leaves"){
    if(!present.at(beat.actor))throw std::invalid_argument("actor is not present: "+beat.actor);
    auto edge=edgeSide(beat.actor,beat.target);
    checkSlide(edge);
    double yaw=edge=="left"?-1.5707963267948966:1.5707963267948966;
    action("exit",beat.actor,cursor,end,{0,0,0},edge);
    face(beat.actor,cursor,end,yaw);
    present[beat.actor]=false;
    cursor=end;continue;
   }
   if(!present.at(beat.actor))throw std::invalid_argument("absent actor requires enters before action: "+beat.actor);
   auto requireTarget=[&](const std::string& id){
    if(!present.at(id))throw std::invalid_argument("absent actor cannot be targeted: "+id);
   };
   if(beat.verb=="says")scene.dialogue.push_back({{cursor,end,beat.actor},beat.line});
   else if(beat.verb=="looks"){
    if(beat.expression)action("expression",beat.actor,cursor,end,{1,0,0},beat.target);
    else{requireTarget(beat.target);action("gaze",beat.actor,cursor,end,{0,0,0},beat.target);}
   }
   else if(beat.verb=="waves")action("wave",beat.actor,cursor,end,{0,0,0});
   else if(beat.verb=="nods")action("nod",beat.actor,cursor,cursor+std::min(span,60u),{1,0,0});
   else if(beat.verb=="shakes head"||beat.verb=="shakes her head")action("shake",beat.actor,cursor,cursor+std::min(span,60u),{1,0,0});
   else if(beat.verb=="jumps")action("jump",beat.actor,cursor,cursor+short_span(30),{0,0,0});
   else if(beat.verb=="falls"){
    action("fall",beat.actor,cursor,cursor+short_span(24),{0,0,0});downed[beat.actor]=true;
   }else if(beat.verb=="recovers"){
    if(!downed.at(beat.actor))throw std::invalid_argument("recovers requires a downed actor");
    action("recover",beat.actor,cursor,cursor+short_span(24),{0,0,0});downed[beat.actor]=false;
   }else if(beat.verb=="faces"){
    requireTarget(beat.target);
    auto q=positions.at(beat.target);face(beat.actor,cursor,end,std::atan2(q.x-pos.x,q.z-pos.z));
   }else if(beat.verb=="draws"){
    if(swords.at(beat.actor))throw std::invalid_argument("sword already drawn");
    action("draw_sword",beat.actor,cursor,std::min(end,cursor+30),{0,0,0});swords[beat.actor]=true;
   }else if(beat.verb=="strikes"||beat.verb=="blocks"||beat.verb=="dodges"){
    requireTarget(beat.target);
    auto q=positions.at(beat.target);
    face(beat.actor,cursor,end,std::atan2(q.x-pos.x,q.z-pos.z));
    face(beat.target,cursor,end,std::atan2(pos.x-q.x,pos.z-q.z));
    std::string kind=beat.verb=="strikes"?"strike":beat.verb=="blocks"?"block":"dodge";
    action(kind,beat.actor,cursor,std::min(end,cursor+45),{0,0,0},beat.target);
   }else if(beat.verb=="walks"||beat.verb=="runs"||beat.verb=="approaches"||beat.verb=="meets"){
    Vec3 q=pos;
    if(beat.verb=="walks"||beat.verb=="runs"){
     double step=beat.verb=="runs"?2.0:1.5;
     q.x+=beat.target=="left"?-step:step;
    }else{
     requireTarget(beat.target);
     auto target=positions.at(beat.target);double d=target.x-pos.x;
     if(std::abs(d)<1.2)throw std::invalid_argument("actors already touching or too close to approach");
     q.x=target.x-(d>0?1.2:-1.2);
    }
    if(std::abs(q.x)>6)throw std::invalid_argument("movement exceeds central stage");
    for(auto& [id,other]:positions)if(id!=beat.actor&&present.at(id)){
     if(other.x>=std::min(pos.x,q.x)-0.8&&other.x<=std::max(pos.x,q.x)+0.8)
      throw std::invalid_argument("movement crosses another actor: "+id);
    }
    if(!nav.clear(pos,q))throw std::invalid_argument("movement blocked by scenery");
    face(beat.actor,cursor,end,std::atan2(q.x-pos.x,q.z-pos.z));
    if(beat.verb=="meets")face(beat.target,cursor,end,std::atan2(q.x-positions.at(beat.target).x,0.0));
    action(beat.verb=="runs"?"run":"move",beat.actor,cursor,end,q);pos=q;
   }else if(beat.verb=="picks up"||beat.verb=="takes"||beat.verb=="drops"||beat.verb=="gives"){
    if(!sceneObjectIds.count(beat.target))throw std::invalid_argument("object is not in this scene: "+beat.target);
    if(beat.verb=="gives")requireTarget(beat.recipient);
    std::string kind=(beat.verb=="picks up"||beat.verb=="takes")?"pickup":beat.verb=="drops"?"drop":"exchange";
    scene.object_events.push_back({cursor,kind,beat.target,beat.actor,beat.verb=="gives"?beat.recipient:std::string{}});
   }
   cursor=end;
  }
  for(auto& [actor,yaw]:initial_yaws){
   bool starts_facing=std::any_of(scene.actions.begin(),scene.actions.end(),[&](const auto& a){return a.kind=="face"&&a.actor==actor&&a.begin==0;});
   if(!starts_facing)action("face",actor,0,1,{yaw,0,0});
  }
  scene.movie.ticks=cursor;
  validate(scene.movie);
  std::vector<SceneSample> compiled;
  if(!scene.movie.combat.empty()||!scene.movie.air.empty()||!scene.objects.empty())compiled=compile_movie(scene.movie);
  if(!scene.objects.empty()){
   auto objectFrames=compile_objects(compiled,scene.objects,scene.object_events);
   for(auto& sample:objectFrames.back()){
    auto& state=objectStates[sample.id];
    state.owner=sample.owner;state.position=sample.position;state.location=spec.location;
   }
  }
  for(auto& a:scene.movie.actors)if(!nav.clear(a.start,a.start))throw std::invalid_argument("blocked actor start");
  for(auto& id:sceneActive){locPositions[id]=positions.at(id);locYaws[id]=yaws.at(id);}
  for(auto& [id,pos]:dragonPositions)locDragonPositions[id]=pos;
  std::vector<DialogueCue> cues;
  for(auto& l:scene.dialogue)cues.push_back(l.cue);
  (void)plan_shots(scene.movie,cues);
  story.scenes.push_back(std::move(scene));
 }
 return story;
}
std::string story_json(const TextStory& story){
 std::ostringstream o;o.imbue(std::locale::classic());o<<std::setprecision(10);
 o<<"{\n  \"schema\":\""<<kStorySchema<<"\",\n  \"appearances\": {";bool first=true;
 for(auto& [id,r]:story.appearances){
  if(!first)o<<',';
  first=false;
  o<<'\n'<<"    "<<quote(id)<<": {\"skin\":";rgb(o,r.skin);o<<",\"shirt\":";rgb(o,r.shirt);o<<",\"pants\":";rgb(o,r.pants);o<<",\"hair\":";rgb(o,r.hair);o<<",\"build\":"<<r.build;
  if(r.height!=1.8)o<<",\"height\":"<<r.height;
  if(r.role!="hero")o<<",\"role\":"<<quote(r.role);
  if(r.voice!="neutral")o<<",\"voice\":"<<quote(r.voice);
  if(!r.accessories.empty()){
   o<<",\"accessories\":[";
   for(size_t k=0;k<r.accessories.size();++k){if(k)o<<',';o<<quote(r.accessories[k]);}
   o<<']';
  }
  o<<'}';
 }
 o<<"\n  },\n  \"scenes\": [";
 for(size_t i=0;i<story.scenes.size();++i){
  auto& s=story.scenes[i];if(i)o<<',';
  o<<"\n    {\"id\":\"scene-"<<i+1<<"\",\"location\":"<<quote(s.location)<<",\"world\":{\"biome\":"<<quote(s.world.biome)<<",\"seed\":"<<s.world.seed<<",\"time\":"<<quote(s.world.time)<<",\"fog\":"<<(s.world.fog?"true":"false");
  if(s.world.weather!="clear")o<<",\"weather\":"<<quote(s.world.weather);
  o<<"},\"version\":1,\"fps\":30,\"ticks\":"<<s.movie.ticks<<",\"navigation\":true,\"dialogue_mode\":\"bubbles\",\"actors\":[";
  for(size_t j=0;j<s.movie.actors.size();++j){auto& a=s.movie.actors[j];if(j)o<<',';o<<"{\"id\":"<<quote(a.id)<<",\"start\":";vec(o,a.start);if(a.sword)o<<",\"sword\":true";if(a.zombie)o<<",\"zombie\":true";if(a.downed)o<<",\"downed\":true";o<<'}';}
  o<<"],\"actions\":[";
  for(size_t j=0;j<s.actions.size();++j){auto& a=s.actions[j];if(j)o<<',';o<<"{\"kind\":"<<quote(a.kind)<<",\"actor\":"<<quote(a.actor)<<",\"begin\":"<<a.begin<<",\"end\":"<<a.end<<",\"destination\":";vec(o,a.destination);if(!a.target.empty())o<<",\"target\":"<<quote(a.target);o<<'}';}
  o<<"],\"objects\":[";
  for(size_t j=0;j<s.objects.size();++j){auto& object=s.objects[j];if(j)o<<',';o<<"{\"id\":"<<quote(object.id)<<",\"position\":";vec(o,object.position);if(!object.owner.empty())o<<",\"owner\":"<<quote(object.owner);o<<'}';}
  o<<']';
  if(!s.creatures.empty()){
   o<<",\"set_assets\":[";
   for(size_t j=0;j<s.creatures.size();++j){auto& c=s.creatures[j];if(j)o<<',';o<<"{\"kind\":\"dragon\",\"id\":"<<quote(c.id)<<",\"position\":";vec(o,c.position);o<<",\"scale\":0.55,\"color\":";rgb(o,c.color);o<<",\"behavior\":\"guard\"}";}
   o<<']';
  }
  if(!s.creature_actions.empty()){
   o<<",\"creature_actions\":[";
   for(size_t j=0;j<s.creature_actions.size();++j){auto& a=s.creature_actions[j];if(j)o<<',';o<<"{\"asset\":"<<quote(a.asset)<<",\"kind\":"<<quote(a.kind)<<",\"begin\":"<<a.begin<<",\"end\":"<<a.end;if(a.has_destination)o<<",\"destination\":";if(a.has_destination)vec(o,a.destination);if(!a.target.empty())o<<",\"target\":"<<quote(a.target);o<<'}';}
   o<<']';
  }
  if(!s.object_events.empty()){
   o<<",\"object_events\":[";
   for(size_t j=0;j<s.object_events.size();++j){auto& e=s.object_events[j];if(j)o<<',';o<<"{\"tick\":"<<e.tick<<",\"kind\":"<<quote(e.kind)<<",\"object\":"<<quote(e.object)<<",\"actor\":"<<quote(e.actor);if(!e.recipient.empty())o<<",\"recipient\":"<<quote(e.recipient);o<<'}';}
   o<<']';
  }
  o<<",\"dialogue\":[";
  for(size_t j=0;j<s.dialogue.size();++j){auto& l=s.dialogue[j];if(j)o<<',';o<<"{\"actor\":"<<quote(l.cue.actor)<<",\"begin\":"<<l.cue.begin<<",\"end\":"<<l.cue.end<<",\"text\":"<<quote(l.text)<<'}';}
  o<<"]}";
 }
 o<<"\n  ]\n}\n";return o.str();
}
}
