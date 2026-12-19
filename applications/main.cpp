#include "core.hpp"
#include "text_director.hpp"
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

int main(int argc,char** argv){
 if(argc==1){
  auto blocks=cineforge::humanoid(1.8);std::cout<<"blocks="<<blocks.size()<<'\n';
  for(auto f:cineforge::walk({0,0,0},{3,0,0},2,30))std::cout<<f.time<<','<<f.position.x<<','<<f.limb_angle<<'\n';
  return 0;
 }
 try{
  if(std::string_view(argv[1])!="plan")throw std::invalid_argument("usage: cineforge plan --prompt TEXT | --prompt-file PATH [--duration SECONDS] --output PATH");
  std::string prompt,output;
  unsigned duration=12;bool supplied=false,duration_supplied=false;
  for(int i=2;i<argc;i+=2){
   if(i+1>=argc)throw std::invalid_argument("missing argument value");
   std::string key=argv[i],value=argv[i+1];
   if(key=="--prompt"||key=="--prompt-file"){
    if(supplied)throw std::invalid_argument("provide only one prompt");
    supplied=true;
    if(key=="--prompt")prompt=value;
    else{
     std::ifstream in(std::filesystem::path(value),std::ios::binary);
     if(!in)throw std::runtime_error("cannot open prompt file");
     char c;while(in.get(c)){if(prompt.size()==16003)throw std::invalid_argument("prompt too large");prompt+=c;}
     if(in.bad())throw std::runtime_error("cannot read prompt file");
     if(prompt.starts_with("\xef\xbb\xbf"))prompt.erase(0,3);
    }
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
  std::ofstream out(std::filesystem::path(output),std::ios::binary|std::ios::trunc);
  if(!out||!(out<<json)||!(out.flush()))throw std::runtime_error("cannot write story");
  std::cout<<"Story plan: "<<output<<'\n';return 0;
 }catch(const std::exception& e){std::cerr<<"CineForge: "<<e.what()<<'\n';return 1;}
}
