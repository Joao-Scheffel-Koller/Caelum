// AI-assisted (docs/map-edges.md): checks of the map edge clipping.
#include "render/MapClip.hpp"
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
mapclip::Vertex V(float x,float z,float u=0,float v=0) {
    return {glm::vec3(x,0,z),glm::vec3(0,1,0),glm::vec2(u,v)};
}
float Area(const std::vector<mapclip::Vertex>& t) {
    float area=0;
    for(std::size_t i=0;i+2<t.size();i+=3) {
        const glm::vec3 a=t[i+1].position-t[i].position,b=t[i+2].position-t[i].position;
        area+=.5f*std::abs(a.x*b.z-a.z*b.x);
    }
    return area;
}
}

int main() {
    mapclip::Rect rect;rect.minX=0;rect.maxX=10;rect.minZ=0;rect.maxZ=10;
    std::vector<mapclip::Vertex> out;

    const mapclip::Vertex inside[3]={V(1,1),V(5,1),V(1,5)};
    mapclip::ClipTriangle(inside,rect,out);
    Check(out.size()==3&&out[1].position==inside[1].position,"a triangle inside is kept unchanged");

    out.clear();
    const mapclip::Vertex outside[3]={V(20,20),V(30,20),V(20,40)};
    mapclip::ClipTriangle(outside,rect,out);
    Check(out.empty(),"a road segment far outside is dropped");

    out.clear();
    // Crosses x=10: the part beyond x=10 is cut away.
    const mapclip::Vertex crossing[3]={V(6,2,0,0),V(14,2,1,0),V(6,6,0,1)};
    mapclip::ClipTriangle(crossing,rect,out);
    Check(out.size()%3==0&&!out.empty(),"a crossing triangle becomes whole triangles");
    for(const auto& v:out)Check(rect.Contains(v.position),"every clipped vertex lies inside the rectangle");
    Check(std::abs(Area(out)-12.0f)<1e-4f,"clipped area is the part with x<=10 (12 of 16 square metres)");
    bool cutHasUv=false;
    for(const auto& v:out)if(std::abs(v.position.x-10)<1e-5f&&std::abs(v.position.z-2)<1e-5f)
        cutHasUv=std::abs(v.uv.x-.5f)<1e-5f;
    Check(cutHasUv,"texture coordinates are interpolated at the cut");

    out.clear();
    // A long triangle crossing a corner is cut by two planes.
    const mapclip::Vertex corner[3]={V(-5,5),V(5,-5),V(5,5)};
    mapclip::ClipTriangle(corner,rect,out);
    for(const auto& v:out)Check(rect.Contains(v.position),"corner cut stays inside");
    Check(std::abs(Area(out)-25.0f)<1e-3f,"corner cut keeps the 5x5 square inside");

    std::cout<<"PASS: "<<checks<<" map clip checks\n";
    return EXIT_SUCCESS;
}
