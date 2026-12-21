#include "core.hpp"
#include "planner.hpp"
#include "studio.hpp"
#include "story_document.hpp"
#include "text_director.hpp"
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

namespace {
std::string read_text_file(const std::filesystem::path& path,std::size_t max_bytes,const char* error){
 std::ifstream in(path,std::ios::binary);
 if(!in)throw std::runtime_error(error);
 std::string value;
 char c;
 while(in.get(c)){
  if(value.size()>=max_bytes)throw std::invalid_argument("input too large");
  value+=c;
 }
 if(in.bad())throw std::runtime_error(error);
 if(value.starts_with("\xef\xbb\xbf"))value.erase(0,3);
 return value;
}
void write_text_file(const std::filesystem::path& path,const std::string& content){
 std::ofstream out(path,std::ios::binary|std::ios::trunc);
 if(!out||!(out<<content)||!(out.flush()))throw std::runtime_error("cannot write output");
}
}

int main(int argc,char** argv){
 if(argc==1){
  auto blocks=cineforge::humanoid(1.8);std::cout<<"blocks="<<blocks.size()<<'\n';
  for(auto f:cineforge::walk({0,0,0},{3,0,0},2,30))std::cout<<f.time<<','<<f.position.x<<','<<f.limb_angle<<'\n';
  return 0;
 }
 try{
  std::string_view command=argv[1];
  if(command=="plan"){
   std::string prompt,output;
   unsigned duration=12;bool supplied=false,duration_supplied=false;
   for(int i=2;i<argc;i+=2){
    if(i+1>=argc)throw std::invalid_argument("missing argument value");
    std::string key=argv[i],value=argv[i+1];
    if(key=="--prompt"||key=="--prompt-file"){
     if(supplied)throw std::invalid_argument("provide only one prompt");
     supplied=true;
     if(key=="--prompt")prompt=value;
     else prompt=read_text_file(std::filesystem::path(value),16003,"cannot read prompt file");
    }else if(key=="--duration"){
     if(duration_supplied)throw std::invalid_argument("duplicate duration");
     duration_supplied=true;
     auto [ptr,ec]=std::from_chars(value.data(),value.data()+value.size(),duration);
     if(ec!=std::errc{}||ptr!=value.data()+value.size())throw std::invalid_argument("invalid duration");
    }else if(key=="--output"){
     if(!output.empty())throw std::invalid_argument("duplicate output");
     output=value;
    }else throw std::invalid_argument("unknown option: "+key);
   }
   if(!supplied||output.empty())throw std::invalid_argument("prompt and output required");
   auto json=cineforge::story_json(cineforge::plan_text(prompt,duration));
   write_text_file(std::filesystem::path(output),json);
   std::cout<<"Story plan: "<<output<<'\n';return 0;
  }
  if(command=="capabilities"){
   std::string output;
   for(int i=2;i<argc;i+=2){
    if(i+1>=argc)throw std::invalid_argument("missing argument value");
    std::string key=argv[i],value=argv[i+1];
    if(key=="--output"){
     if(!output.empty())throw std::invalid_argument("duplicate output");
     output=value;
    }else throw std::invalid_argument("unknown option: "+key);
   }
   auto json=cineforge::capabilities_json();
   if(output.empty())std::cout<<json<<'\n';
   else{write_text_file(std::filesystem::path(output),json);std::cout<<"Capabilities: "<<output<<'\n';}
   return 0;
  }
  if(command=="validate-script"){
   std::string prompt,output;
   unsigned duration=12;bool supplied=false,duration_supplied=false;
   for(int i=2;i<argc;i+=2){
    if(i+1>=argc)throw std::invalid_argument("missing argument value");
    std::string key=argv[i],value=argv[i+1];
    if(key=="--prompt"||key=="--prompt-file"){
     if(supplied)throw std::invalid_argument("provide only one prompt");
     supplied=true;
     if(key=="--prompt")prompt=value;
     else prompt=read_text_file(std::filesystem::path(value),16003,"cannot read prompt file");
    }else if(key=="--duration"){
     if(duration_supplied)throw std::invalid_argument("duplicate duration");
     duration_supplied=true;
     auto [ptr,ec]=std::from_chars(value.data(),value.data()+value.size(),duration);
     if(ec!=std::errc{}||ptr!=value.data()+value.size())throw std::invalid_argument("invalid duration");
    }else if(key=="--output"){
     if(!output.empty())throw std::invalid_argument("duplicate output");
     output=value;
    }else throw std::invalid_argument("unknown option: "+key);
   }
   if(!supplied)throw std::invalid_argument("prompt required");
   auto result=cineforge::validate_script(prompt,duration);
   auto json=cineforge::write_json(cineforge::script_validation_json_value(result));
   if(output.empty())std::cout<<json<<'\n';
   else write_text_file(std::filesystem::path(output),json);
   if(!result.ok){std::cerr<<"Validation failed: "<<result.error<<'\n';return 1;}
   std::cout<<"Validation passed: "<<result.scenes<<" scenes, "<<result.frames<<" frames\n";
   return 0;
  }
  if(command=="resolve-story"){
   std::string input,output;
   for(int i=2;i<argc;i+=2){
    if(i+1>=argc)throw std::invalid_argument("missing argument value");
    std::string key=argv[i],value=argv[i+1];
    if(key=="--input"){
     if(!input.empty())throw std::invalid_argument("duplicate input");
     input=value;
    }else if(key=="--output"){
     if(!output.empty())throw std::invalid_argument("duplicate output");
     output=value;
    }else throw std::invalid_argument("unknown option: "+key);
   }
   if(input.empty()||output.empty())throw std::invalid_argument("input and output required");
   auto source=read_text_file(std::filesystem::path(input),16u*1024u*1024u,"cannot read story file");
   auto resolved=cineforge::resolve_story_json(source);
   write_text_file(std::filesystem::path(output),resolved);
   std::cout<<"Resolved story: "<<output<<'\n';return 0;
  }
  if(command=="story-info"){
   std::string input,output;
   for(int i=2;i<argc;i+=2){
    if(i+1>=argc)throw std::invalid_argument("missing argument value");
    std::string key=argv[i],value=argv[i+1];
    if(key=="--input"){
     if(!input.empty())throw std::invalid_argument("duplicate input");
     input=value;
    }else if(key=="--output"){
     if(!output.empty())throw std::invalid_argument("duplicate output");
     output=value;
    }else throw std::invalid_argument("unknown option: "+key);
   }
   if(input.empty())throw std::invalid_argument("input required");
   auto source=read_text_file(std::filesystem::path(input),16u*1024u*1024u,"cannot read story file");
   auto json=cineforge::story_info_json(source);
   if(output.empty())std::cout<<json<<'\n';
   else{write_text_file(std::filesystem::path(output),json);std::cout<<"Story info: "<<output<<'\n';}
   return 0;
  }
  if(command=="story-edit"){
   std::string input,output;
   cineforge::StoryEdit edit;
   for(int i=2;i<argc;i+=2){
    if(i+1>=argc)throw std::invalid_argument("missing argument value");
    std::string key=argv[i],value=argv[i+1];
    if(key=="--input"){
     if(!input.empty())throw std::invalid_argument("duplicate input");
     input=value;
    }else if(key=="--output"){
     if(!output.empty())throw std::invalid_argument("duplicate output");
     output=value;
    }else if(key=="--style"){
     if(edit.has_style())throw std::invalid_argument("duplicate style");
     edit.style=value;
    }else if(key=="--dialogue-mode"){
     if(edit.has_dialogue_mode())throw std::invalid_argument("duplicate dialogue mode");
     edit.dialogue_mode=value;
    }else if(key=="--scene"){
     if(edit.has_scene())throw std::invalid_argument("duplicate scene");
     edit.scene=value;
    }else if(key=="--time"){
     if(edit.has_time())throw std::invalid_argument("duplicate time");
     edit.time=value;
    }else if(key=="--weather"){
     if(edit.has_weather())throw std::invalid_argument("duplicate weather");
     edit.weather=value;
    }else throw std::invalid_argument("unknown option: "+key);
   }
   if(input.empty()||output.empty())throw std::invalid_argument("input and output required");
   auto source=read_text_file(std::filesystem::path(input),16u*1024u*1024u,"cannot read story file");
   auto json=cineforge::edit_story_json(source,edit);
   write_text_file(std::filesystem::path(output),json);
   std::cout<<"Edited story: "<<output<<'\n';return 0;
  }
  throw std::invalid_argument("usage: cineforge plan --prompt TEXT | --prompt-file PATH [--duration SECONDS] --output PATH | cineforge capabilities [--output PATH] | cineforge validate-script --prompt TEXT | --prompt-file PATH [--duration SECONDS] [--output PATH] | cineforge resolve-story --input PATH --output PATH | cineforge story-info --input PATH [--output PATH] | cineforge story-edit --input PATH --output PATH [--style STYLE] [--dialogue-mode MODE] [--scene ID] [--time TIME] [--weather WEATHER]");
 }catch(const std::exception& e){std::cerr<<"CineForge: "<<e.what()<<'\n';return 1;}
}
