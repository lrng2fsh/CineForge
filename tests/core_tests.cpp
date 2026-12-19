#include "core.hpp"
#include <stdexcept>
int main(){using namespace cineforge;auto f=walk({0,0,0},{3,0,0},2,30);if(f.size()!=61||f.back().position.x!=3||humanoid(1.8).size()!=6)return 1;try{walk({},{},0,30);return 2;}catch(const std::invalid_argument&){}return 0;}
