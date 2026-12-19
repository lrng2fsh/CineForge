#include "director.hpp"
int main(){
 using namespace cineforge;
 MovieIR m;m.actors={{"a",{0,0,0}},{"b",{1,0,0}}};
 auto s=plan_shots(m,{{30,60,"a"},{60,90,"b"}});
 if(s.size()!=5||s.front().begin!=0||s.back().end!=121||s[1].actor!="a"||s[2].actor!="b"||s[3].kind!="reaction")return 1;
 for(size_t i=1;i<s.size();++i)if(s[i-1].end!=s[i].begin)return 2;
 auto f=compile_movie(m);direct_shots(f,s);
 return 0;
}
