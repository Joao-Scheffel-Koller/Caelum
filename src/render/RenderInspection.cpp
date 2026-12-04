#include "render/RenderInspection.hpp"
#include "mission/Airports.hpp"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <vector>
#include <fstream>
#include <cstdio>
#include <stdexcept>
#include <cstring>

namespace {
struct View {const char* name;glm::vec3 eye,target,up;};
const View Views[]={
    {"bezier-start",{0,0,0},{0,0,0},{0,1,0}},
    {"runway-low",{5237,7,6220},{5240,0,6470},{0,1,0}},
    {"runway-high",{5237,140,6200},{5240,0,6500},{0,1,0}},
    {"airport-top",{5300,800,7000},{5300,0,7000},{0,0,-1}},
    {"park-north",{4470,450,6500},{4470,0,6500},{0,0,-1}},
    {"park-center",{4470,450,7100},{4470,0,7100},{0,0,-1}},
    {"park-south",{4300,650,7700},{4300,0,7700},{0,0,-1}},
    {"city",{3700,500,5900},{4200,0,5700},{0,1,0}},
    {"galeao",{0,0,0},{0,0,0},{0,1,0}},
    {"destination-far",{0,0,0},{0,0,0},{0,1,0}},
    {"aircraft",{5190,14,6295},{5237,6,6295},{0,1,0}},
    {"runway-move-a",{5237,12,6250},{5240,0,6500},{0,1,0}},
    {"runway-move-b",{5237,12,6260},{5240,0,6510},{0,1,0}},
    {"runway-move-c",{5237,12,6270},{5240,0,6520},{0,1,0}},
    {"cockpit",{0,0,0},{0,0,0},{0,1,0}},
    {"bezier-later",{0,0,0},{0,0,0},{0,1,0}},
    // AI-assisted: grazing views over the asphalt/grass overlap measured near
    // (4400, 6200) and over the apron, where coplanar layers z-fight.
    {"coplanar-near",{4300,12,6020},{4450,0,6230},{0,1,0}},
    {"coplanar-far",{5237,30,6290},{4400,0,6200},{0,1,0}},
    // Small camera steps over the same overlap: z-fighting shows as pixels
    // that swap between grass and asphalt from one step to the next.
    {"coplanar-step-a",{4330.0f,35,6100},{4450,0,6250},{0,1,0}},
    {"coplanar-step-b",{4330.3f,35,6100},{4450,0,6250},{0,1,0}},
    {"coplanar-step-c",{4330.6f,35,6100},{4450,0,6250},{0,1,0}},
    {"coplanar-step-d",{4330.9f,35,6100},{4450,0,6250},{0,1,0}},
    // Same camera ~0.5 s apart next to a park tree: only the wind moves.
    {"wind-a",{4262,4,6622},{4280,5,6640},{0,1,0}},
    {"wind-b",{4262,4,6622},{4280,5,6640},{0,1,0}},
    // AI-assisted (docs/trees.md): a 3D tree at eye height, and a park seen
    // from 60 m with near 3D trees and far billboards (500 m switch), and the
    // densest woods of the map (about 9 000 3D trees within 500 m).
    {"trees-close",{4266,1.7f,6626},{4280,6,6640},{0,1,0}},
    {"trees-park",{4470,60,6250},{4470,0,6800},{0,1,0}},
    {"trees-dense",{-4500,40,6300},{-4500,0,6900},{0,1,0}},
    // AI-assisted (docs/map-edges.md): the west and south edges of the map,
    // where roads, rails and power lines used to continue past the ground.
    {"edge-west",{-5200,400,1500},{-9000,0,1500},{0,1,0}},
    {"edge-south",{-2000,500,6500},{-2000,0,11000},{0,1,0}},
    // AI-assisted (docs/surface-detail.md): the aircraft from 8 m on its left,
    // to see the triplanar detail on materials without an image.
    {"aircraft-close",{5229,2.5f,6299},{5237.2f,1.5f,6298.5f},{0,1,0}},
    // AI-assisted: Flamengo waterfront, where same-priority ground layers
    // overlap (sand circle and earth footpaths over grass). Steps of 0.3 m.
    {"flamengo-top",{4200,350,8500},{4200,0,8500},{0,0,-1}},
    {"flamengo-sand-a",{4200.0f,25,8760},{4240,0,8815},{0,1,0}},
    {"flamengo-sand-b",{4200.3f,25,8760},{4240,0,8815},{0,1,0}},
    {"flamengo-earth-a",{4440.0f,20,8150},{4540,0,8276},{0,1,0}},
    {"flamengo-earth-b",{4440.3f,20,8150},{4540,0,8276},{0,1,0}},
    // Eye 2 m above the runway: distant ground must stay drawn under the
    // buildings near the horizon (too large a polygon-offset factor hid it).
    {"horizon-south",{5240,2,6300},{5320,2,7500},{0,1,0}},
    // AI-assisted: pilots seen through the light aircraft windshield at the spawn
    // (cabin ~2.2 m ahead of the wheel point, nose towards +Z).
    {"pilot-front",{5237.6f,3.6f,6303.5f},{5237.1f,2.1f,6297.4f},{0,1,0}},
    // A320 (default aircraft) at the spawn: cockpit ~16.4 m ahead of the wheel
    // point, 4.2 m up; through the windshield and the captain's side window.
    {"a320-pilots-front",{5238.6f,4.9f,6319.5f},{5238.2f,4.1f,6312.1f},{0,1,0}},
    {"a320-pilots-side",{5243.2f,4.6f,6312.2f},{5238.9f,4.3f,6312.0f},{0,1,0}}
};
const int Count=sizeof(Views)/sizeof(Views[0]);
const int FramesPerView=30;
}

bool RenderInspection::Cockpit() const {
    return std::strcmp(Views[frame/FramesPerView].name,"cockpit")==0;
}

CameraPose RenderInspection::Camera(const CameraFrame& aircraft,const FlightPose& traffic) const {
    const auto& view=Views[frame/FramesPerView];
    CameraPose pose;
    if(std::strcmp(view.name,"galeao")==0||std::strcmp(view.name,"destination-far")==0) {
        const auto& runways=mission::Galeao().runways;
        glm::dvec3 center(0);
        for(const auto& runway:runways)center+=(runway.start+runway.end)*.5;
        center/=double(runways.size());
        const bool distant=std::strcmp(view.name,"destination-far")==0;
        pose.position=distant?aircraft.orbitTarget+glm::vec3(0,150,0):
                              glm::vec3(center)+glm::vec3(1200,1000,2200);
        pose.forward=glm::normalize(glm::vec3(center)+glm::vec3(0,distant?450.0f:225.0f,0)-pose.position);
        return pose;
    }
    if(std::strncmp(view.name,"bezier-",7)==0) {
        pose.position=traffic.position-traffic.forward*90.0f+traffic.right*65.0f+glm::vec3(0,25,0);
        pose.forward=glm::normalize(traffic.position-pose.position);
        if(frame%FramesPerView==0) {
            std::printf("Traffic %s: (%.3f, %.3f, %.3f)\n",view.name,traffic.position.x,traffic.position.y,traffic.position.z);
            std::fflush(stdout);
        }
        return pose;
    }
    if(Cockpit()) {
        pose.position=glm::vec3(aircraft.aircraftModel*glm::vec4(aircraft.cockpitEyeLocal,1));
        pose.forward=glm::normalize(glm::vec3(aircraft.aircraftModel[0]));
        pose.up=glm::normalize(glm::vec3(aircraft.aircraftModel[1]));
        pose.nearPlane=.05f;
        return pose;
    }
    pose.position=view.eye;
    pose.forward=glm::normalize(view.target-view.eye);
    pose.up=view.up;
    return pose;
}

bool RenderInspection::Capture(GLFWwindow* window) {
    if(++frame%FramesPerView!=0)return false;
    int width,height;glfwGetFramebufferSize(window,&width,&height);
    std::vector<unsigned char> pixels(size_t(width)*height*3);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(0,0,width,height,GL_RGB,GL_UNSIGNED_BYTE,pixels.data());
    const std::string file=prefix+"-"+Views[frame/FramesPerView-1].name+".ppm";
    std::ofstream output(file,std::ios::binary);
    output<<"P6\n"<<width<<" "<<height<<"\n255\n";
    for(int row=height-1;row>=0;--row)
        output.write(reinterpret_cast<const char*>(pixels.data()+size_t(row)*width*3),width*3);
    if(!output)throw std::runtime_error("Cannot save inspection: "+file);
    const GLenum error=glGetError();
    if(error!=GL_NO_ERROR)throw std::runtime_error("OpenGL inspection error "+std::to_string(error));
    std::printf("Inspection: %s (%dx%d), OpenGL OK\n",file.c_str(),width,height);
    std::fflush(stdout);
    return frame>=Count*FramesPerView;
}
