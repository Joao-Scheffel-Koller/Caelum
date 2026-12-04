#include "render/TreeField.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <tuple>

// FONTE: codigo base do professor, include/matrices.h (definido em main.cpp).
// Forward declarations avoid duplicating the header's non-inline definitions.
glm::mat4 Matrix_Translate(float tx,float ty,float tz);
glm::mat4 Matrix_Scale(float sx,float sy,float sz);
glm::mat4 Matrix_Rotate_Y(float angle);

namespace trees {

float Yaw(const glm::vec3& base) {
    // Integer hash of the position in decimetres (stable across platforms).
    const auto x=static_cast<unsigned>(static_cast<long long>(std::floor(base.x*10.0f)));
    const auto z=static_cast<unsigned>(static_cast<long long>(std::floor(base.z*10.0f)));
    unsigned h=x*73856093u^z*19349663u;
    h^=h>>13;h*=0x5bd1e995u;h^=h>>15;
    return static_cast<float>(h%3600u)*(6.28318531f/3600.0f);
}

glm::mat4 InstanceMatrix(const Tree& tree) {
    return Matrix_Translate(tree.base.x,tree.base.y,tree.base.z)*
           Matrix_Rotate_Y(Yaw(tree.base))*
           Matrix_Scale(tree.width,tree.height,tree.width);
}

std::vector<Group> GroupByCell(std::vector<Tree>& trees,float cellSize) {
    if(!(cellSize>0)||!std::isfinite(cellSize))throw std::invalid_argument("Tree cell size must be positive");
    const auto cell=[cellSize](const Tree& t) {
        return std::make_tuple(static_cast<int>(t.kind),
                               static_cast<long long>(std::floor(t.base.x/cellSize)),
                               static_cast<long long>(std::floor(t.base.z/cellSize)));
    };
    std::stable_sort(trees.begin(),trees.end(),[&](const Tree& a,const Tree& b){return cell(a)<cell(b);});
    std::vector<Group> groups;
    for(std::size_t i=0;i<trees.size();++i) {
        const Tree& t=trees[i];
        const float radius=t.width*.5f;
        const glm::vec3 low(t.base.x-radius,t.base.y,t.base.z-radius);
        const glm::vec3 high(t.base.x+radius,t.base.y+t.height,t.base.z+radius);
        if(groups.empty()||cell(trees[groups.back().first])!=cell(t)) {
            Group group;group.kind=t.kind;group.first=i;group.count=0;group.min=low;group.max=high;
            groups.push_back(group);
        }
        Group& group=groups.back();
        ++group.count;
        group.min=glm::min(group.min,low);group.max=glm::max(group.max,high);
    }
    return groups;
}

float MinDistance(const glm::vec3& point,const glm::vec3& low,const glm::vec3& high) {
    return glm::length(glm::max(glm::max(low-point,point-high),glm::vec3(0.0f)));
}
float MaxDistance(const glm::vec3& point,const glm::vec3& low,const glm::vec3& high) {
    return glm::length(glm::max(glm::abs(point-low),glm::abs(point-high)));
}
} // namespace trees
