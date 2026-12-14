#include "levibuild/ShapeGenerator.hpp"

#include <algorithm>
#include <cassert>
#include <iostream>

using namespace levibuild::core;

namespace {
bool contains(const std::vector<BlockPos>& blocks, BlockPos wanted) {
    return std::find(blocks.begin(), blocks.end(), wanted) != blocks.end();
}
void test_line() {
    auto r = generate_shape({ShapeMode::Line, {0,0,0}, {2,2,2}});
    assert(r.ok() && r.blocks.size() == 3 && contains(r.blocks,{1,1,1}));
}
void test_floor() {
    auto r = generate_shape({ShapeMode::Floor, {0,4,0}, {2,99,1}});
    assert(r.ok() && r.blocks.size() == 6 && contains(r.blocks,{2,4,1}));
}
void test_hollow_cube() {
    auto r = generate_shape({ShapeMode::Cube, {0,0,0}, {2,2,2}, true});
    assert(r.ok() && r.blocks.size() == 26 && !contains(r.blocks,{1,1,1}));
}
void test_wall() {
    auto r = generate_shape({ShapeMode::Wall, {0,0,3}, {2,2,3}});
    assert(r.ok() && r.blocks.size() == 9 && contains(r.blocks,{1,1,3}));
}
void test_circle() {
    auto r = generate_shape({ShapeMode::Circle, {0,5,0}, {2,5,0}, true});
    assert(r.ok() && r.blocks.size() == 12 && !contains(r.blocks,{0,5,0}));
}
void test_cylinder() {
    auto r = generate_shape({ShapeMode::Cylinder, {0,0,0}, {1,2,0}});
    assert(r.ok() && r.blocks.size() == 15);
}
void test_sphere() {
    auto r = generate_shape({ShapeMode::Sphere, {0,0,0}, {1,0,0}});
    assert(r.ok() && r.blocks.size() == 7);
}
void test_limit() {
    auto r = generate_shape({ShapeMode::Cube, {0,0,0}, {100,100,100}, false, 50});
    assert(!r.ok() && r.blocks.empty());
}
}
int main() {
    test_line(); test_floor(); test_hollow_cube(); test_wall();
    test_circle(); test_cylinder(); test_sphere(); test_limit();
    std::cout << "All LeviBuild+ geometry tests passed.\n";
}
