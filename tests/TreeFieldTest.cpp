// AI-assisted (docs/trees.md): CPU checks of the tree instances.
#include "render/TreeField.hpp"
// FONTE: codigo base do professor, include/matrices.h.
#include "matrices.h"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {
int checks=0;
void Check(bool condition,const std::string& message) {
    ++checks;
    if(!condition){std::cerr<<"FAIL: "<<message<<'\n';std::exit(EXIT_FAILURE);}
}
bool Near(const glm::vec3& a,const glm::vec3& b,float epsilon=1e-3f) {return glm::length(a-b)<epsilon;}
trees::Tree Make(float x,float z,float height,float width,trees::Kind kind=trees::Kind::Broadleaf) {
    trees::Tree t;t.base=glm::vec3(x,0,z);t.height=height;t.width=width;t.kind=kind;return t;
}
}

int main() {
    // The Model matrix takes the unit tree to the billboard it replaces.
    const auto tree=Make(4279.623f,6639.573f,10,5);
    const glm::mat4 m=trees::InstanceMatrix(tree);
    Check(Near(glm::vec3(m*glm::vec4(0,0,0,1)),tree.base),"unit base lands on the trunk position");
    Check(Near(glm::vec3(m*glm::vec4(0,1,0,1)),tree.base+glm::vec3(0,10,0)),"unit top lands at the tree height");
    Check(std::abs(glm::length(glm::vec3(m[0]))-5)<1e-3f&&std::abs(glm::length(glm::vec3(m[2]))-5)<1e-3f,
          "crown width scales both horizontal axes");
    Check(std::abs(glm::vec3(m[0]).y)<1e-5f&&std::abs(glm::vec3(m[2]).y)<1e-5f,"trees stay upright (yaw only)");
    Check(trees::Yaw(tree.base)==trees::Yaw(tree.base),"yaw is deterministic");
    Check(trees::Yaw(tree.base)!=trees::Yaw(tree.base+glm::vec3(3,0,0)),"neighbouring trees face different ways");
    Check(trees::Yaw(glm::vec3(-5000,0,-6000))>=0&&trees::Yaw(glm::vec3(-5000,0,-6000))<6.2832f,"yaw in [0, 2 pi)");

    // Grouping: sorted by kind and cell, boxes contain every tree of the group.
    std::vector<trees::Tree> field={Make(10,10,8,4),Make(450,10,8,4),Make(20,30,12,6,trees::Kind::Conifer),
                                    Make(30,15,9,5),Make(-10,-10,7,3)};
    const auto groups=trees::GroupByCell(field,200);
    std::size_t total=0;
    for(const auto& g:groups) {
        total+=g.count;
        for(std::size_t i=g.first;i<g.first+g.count;++i) {
            const auto& t=field[i];
            Check(t.kind==g.kind,"a group holds a single tree kind");
            Check(t.base.x-t.width*.5f>=g.min.x&&t.base.x+t.width*.5f<=g.max.x&&t.base.y+t.height<=g.max.y,
                  "group box contains its trees");
        }
    }
    Check(total==field.size(),"every tree belongs to exactly one group");
    Check(groups.size()==4,"two broad-leaved cells, one negative cell and one conifer cell");

    // Distances used to skip whole cells.
    const glm::vec3 low(0,0,0),high(10,10,10);
    Check(trees::MinDistance(glm::vec3(5,5,5),low,high)==0,"inside the box: distance 0");
    Check(std::abs(trees::MinDistance(glm::vec3(13,5,14),low,high)-5)<1e-5f,"closest distance to a box edge");
    Check(std::abs(trees::MaxDistance(glm::vec3(0,0,0),low,high)-std::sqrt(300.0f))<1e-4f,"farthest corner");
    std::cout<<"PASS: "<<checks<<" tree field checks\n";
    return EXIT_SUCCESS;
}
