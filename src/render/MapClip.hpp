#ifndef CAELUM_MAP_CLIP_HPP
#define CAELUM_MAP_CLIP_HPP
// AI-assisted (docs/map-edges.md): cut the map at the rectangle covered by its
// ground. OSM2World exports whole roads, rails and power lines even when they
// only cross the edge of the extract, so they used to float past the ground.
// CPU only (no OpenGL), so it is testable without a window.
#include <glm/glm.hpp>
#include <vector>

namespace mapclip {
// Axis-aligned rectangle in the horizontal plane (X and Z, metres).
struct Rect {
    float minX=0,maxX=0,minZ=0,maxZ=0;
    bool Contains(const glm::vec3& p) const {return p.x>=minX&&p.x<=maxX&&p.z>=minZ&&p.z<=maxZ;}
};
// A vertex with the attributes interpolated along a cut edge.
struct Vertex {glm::vec3 position,normal;glm::vec2 uv;};

// Sutherland-Hodgman: clips the triangle against the four sides of the
// rectangle (as vertical planes) and appends the result to output as
// triangles (3 vertices each, fan of the clipped polygon). Appends nothing
// when the triangle is entirely outside, and the triangle itself when it is
// entirely inside.
void ClipTriangle(const Vertex triangle[3],const Rect& rect,std::vector<Vertex>& output);
} // namespace mapclip
#endif
