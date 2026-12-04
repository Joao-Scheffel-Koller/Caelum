#include "render/MapClip.hpp"

namespace mapclip {
namespace {
Vertex Lerp(const Vertex& a,const Vertex& b,float t) {
    Vertex v;
    v.position=a.position+(b.position-a.position)*t;
    v.normal=a.normal+(b.normal-a.normal)*t;
    v.uv=a.uv+(b.uv-a.uv)*t;
    return v;
}

// One clipping plane: keep the side where sign*(coordinate - limit) <= 0.
// axis 0 = X, 2 = Z.
void ClipPolygon(std::vector<Vertex>& polygon,int axis,float limit,float sign) {
    std::vector<Vertex> result;
    const auto distance=[&](const Vertex& v){return sign*(v.position[axis]-limit);};
    for(std::size_t i=0;i<polygon.size();++i) {
        const Vertex& current=polygon[i];
        const Vertex& next=polygon[(i+1)%polygon.size()];
        const float dc=distance(current),dn=distance(next);
        if(dc<=0)result.push_back(current);                 // current is inside: keep it
        if((dc<0&&dn>0)||(dc>0&&dn<0))                       // the edge crosses the plane
            result.push_back(Lerp(current,next,dc/(dc-dn)));  // add the crossing point
    }
    polygon.swap(result);
}
} // namespace

void ClipTriangle(const Vertex triangle[3],const Rect& rect,std::vector<Vertex>& output) {
    const bool inside=rect.Contains(triangle[0].position)&&rect.Contains(triangle[1].position)&&
                      rect.Contains(triangle[2].position);
    if(inside) {output.insert(output.end(),triangle,triangle+3);return;}
    std::vector<Vertex> polygon(triangle,triangle+3);
    ClipPolygon(polygon,0,rect.maxX, 1.0f);   // keep x <= maxX
    ClipPolygon(polygon,0,rect.minX,-1.0f);   // keep x >= minX
    ClipPolygon(polygon,2,rect.maxZ, 1.0f);   // keep z <= maxZ
    ClipPolygon(polygon,2,rect.minZ,-1.0f);   // keep z >= minZ
    // A convex polygon (at most 7 vertices) becomes a triangle fan.
    for(std::size_t i=1;i+1<polygon.size();++i) {
        output.push_back(polygon[0]);output.push_back(polygon[i]);output.push_back(polygon[i+1]);
    }
}
} // namespace mapclip
