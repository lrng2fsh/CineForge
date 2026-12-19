#pragma once
#include <vector>
#include <cstdint>
namespace cineforge {
struct Vec3 { double x,y,z; };
struct Block { Vec3 center, size; };
struct Frame { double time; Vec3 position; double limb_angle; };
std::vector<Block> humanoid(double height);
std::vector<Frame> walk(Vec3 start, Vec3 end, double seconds, unsigned fps);
}
