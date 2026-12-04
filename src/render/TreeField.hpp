#ifndef CAELUM_TREE_FIELD_HPP
#define CAELUM_TREE_FIELD_HPP
// AI-assisted (docs/trees.md): the map's trees as instances of two unit tree
// meshes. CPU only (no OpenGL), so it is testable without a window.
#include <glm/glm.hpp>
#include <cstddef>
#include <vector>

namespace trees {
enum class Kind { Broadleaf=0, Conifer=1 };

// One tree read from an OSM2World billboard: where it stands and its size.
struct Tree {
    glm::vec3 base{0.0f};   // Centre of the trunk at ground level, world metres.
    float height=0.0f;      // Billboard height.
    float width=0.0f;       // Billboard width (crown diameter).
    Kind kind=Kind::Broadleaf;
};

// Deterministic yaw (radians) from the position, so neighbouring trees differ
// but every run and every frame draws the same forest.
float Yaw(const glm::vec3& base);

// Model matrix of the unit tree (base at the origin, height 1, width 1):
// Matrix_Translate(base) * Matrix_Rotate_Y(yaw) * Matrix_Scale(width,height,width).
glm::mat4 InstanceMatrix(const Tree& tree);

// A run of instances of one kind in one square cell of the map, with the
// box that contains all of them (for frustum and distance tests).
struct Group {
    Kind kind=Kind::Broadleaf;
    std::size_t first=0,count=0;
    glm::vec3 min{0.0f},max{0.0f};
};

// Sorts trees by kind and cell and returns one group per non-empty cell.
std::vector<Group> GroupByCell(std::vector<Tree>& trees,float cellSize);

// Closest and farthest distance from a point to an axis-aligned box.
float MinDistance(const glm::vec3& point,const glm::vec3& low,const glm::vec3& high);
float MaxDistance(const glm::vec3& point,const glm::vec3& low,const glm::vec3& high);
} // namespace trees
#endif
