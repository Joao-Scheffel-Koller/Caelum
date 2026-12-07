// AI-assisted CPU regression checks using material names from the real assets.
#include "render/MaterialPolicy.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>

namespace {
int checks=0;
void Check(bool condition,const char* message) {
    ++checks;
    if(!condition) {std::cerr<<"FAIL: "<<message<<'\n';std::exit(EXIT_FAILURE);}
}
void Image(const char* name,const char* path,MaterialLayer layer) {
    const auto policy=ClassifyMaterial(name,path,true,true);
    Check(policy.layer==layer,name);
    Check(policy.procedural==ProceduralSurface::NONE,"image material keeps supplied texture");
}
}

int main() {
    Image("ASPHALT_0","textures/afba57240769_Asphalt010_Color.png",MaterialLayer::BASE);
    Image("ROAD_MARKING_DASHED_0","textures/afba57240769_Asphalt010_Color.png",MaterialLayer::BASE);
    Image("ROAD_MARKING_DASHED_1","textures/23c218772c21_road_marking_dash.png",MaterialLayer::DECAL);
    Image("MAT_13_0","textures/afba57240769_Asphalt010_Color.png",MaterialLayer::BASE);
    Image("MAT_13_1","textures/3a0c7ad66a72_runway_centerline_stripes.png",MaterialLayer::DECAL);
    Image("MAT_16_1","textures/3a0c7ad66a72_runway_centerline_stripes.png",MaterialLayer::DECAL);
    Image("MAT_0_1","textures/7b0e4d51fbd4_road_marking_crossing.png",MaterialLayer::DECAL);
    Image("MAT_20_1","textures/e81b24d05414_tex-helipad_markings-15298634225582335805.png",MaterialLayer::DECAL);
    Image("MAT_23_1","textures/7e2f09469e1b_Windows_Color.png",MaterialLayer::DECAL);
    Image("PITCH_SOCCER_0","textures/066b3d2a2f4e_Grass-2048.JPG",MaterialLayer::BASE);
    Image("PITCH_SOCCER_1","textures/6b27129d98fe_pitchSoccer.png",MaterialLayer::DECAL);
    Image("PITCH_TENNIS_CLAY_1","textures/c0cfe76c79ac_pitchTennis.png",MaterialLayer::DECAL);
    Image("PITCH_BEACHVOLLEYBALL_1","textures/2e6d0c57306d_pitchBeachvolleyball.png",MaterialLayer::DECAL);
    Image("TREE_BILLBOARD_BROAD_LEAVED_0","textures/311ded243f5d_arbaro_tree_broad_leaved.png",MaterialLayer::BASE);
    Image("TREE_BILLBOARD_CONIFEROUS_0","textures/bcd526a81eba_arbaro_tree_coniferous.png",MaterialLayer::BASE);
    Image("CHAIN_LINK_FENCE_0","textures/1e9ecd31ca79_Fence006_Color.png",MaterialLayer::BASE);
    Image("POWER_TOWER_VERTICAL_0","textures/ee3cc833bce4_powertower_vertical.png",MaterialLayer::BASE);
    Image("TENNIS_NET_0","textures/eda115b410a8_tennis_net.png",MaterialLayer::BASE);
    Image("GLASS_0","textures/817138bb6971_Glass_Color.jpg",MaterialLayer::BASE);
    Image("WATER_0","textures/79e4126a535c_P1140080E_Water.jpg",MaterialLayer::BASE);
    Image("BUILDING_DEFAULT_0","textures/c63b921b3612_Plaster002_Color.jpg",MaterialLayer::BASE);
    Image("MAT_99_2","textures/overlay-alpha.png",MaterialLayer::DECAL);
    Image("MAT_99_1","textures/tree_billboard.png",MaterialLayer::BASE);

    const auto paint=ClassifyMaterial("TAXIWAY_CENTER_MARKING_0","",false,true);
    Check(paint.layer==MaterialLayer::DECAL,"plain yellow taxiway paint is a decal");
    Check(paint.procedural==ProceduralSurface::PAINT,"plain yellow paint receives procedural detail");
    const auto fence=ClassifyMaterial("METAL_FENCE_0","",false,true);
    Check(fence.layer==MaterialLayer::BASE,"physical metal fence is not a decal");
    Check(fence.procedural==ProceduralSurface::METAL,"metal receives procedural fallback");
    Check(ClassifyMaterial("grass","",false,true).procedural==ProceduralSurface::GRASS,"unmapped grass fallback");
    // AI-assisted (docs/surface-detail.md): plain aircraft materials get a
    // triplanar image by kind instead of the faint map procedural detail.
    Check(ClassifyMaterial("Exterior_white","",false,false).detail==SurfaceDetail::PAINTED,"plain aircraft exterior is painted metal");
    Check(ClassifyMaterial("metal_1","",false,false).detail==SurfaceDetail::METAL,"aircraft metal");
    Check(ClassifyMaterial("black_leather","",false,false).detail==SurfaceDetail::FABRIC,"aircraft leather is fabric");
    Check(ClassifyMaterial("CabinSeat","",false,false).detail==SurfaceDetail::FABRIC,"light aircraft seat is fabric");
    Check(ClassifyMaterial("CabinFloor","",false,false).detail==SurfaceDetail::FLOOR,"light aircraft floor");
    Check(ClassifyMaterial("Propeller_Red","",false,false).detail==SurfaceDetail::METAL,"propeller blades are metal");
    Check(ClassifyMaterial("","",false,false).detail==SurfaceDetail::PLASTIC,"unknown plain aircraft material is plastic");
    Check(ClassifyMaterial("metal_1","",false,false).procedural==ProceduralSurface::NONE,"aircraft no longer uses the map procedural");
    for(auto kind:{SurfaceDetail::METAL,SurfaceDetail::PAINTED,SurfaceDetail::PLASTIC,SurfaceDetail::FABRIC,
                   SurfaceDetail::FLOOR,SurfaceDetail::LIVERY}) {
        const auto spec=DetailFor(kind);
        Check(spec.image!=nullptr&&spec.tileMeters>0&&spec.strength>0&&spec.strength<=1,"every detail kind has an image");
        Check(std::ifstream(std::string(CAELUM_DATA_DIR "/")+spec.image).good(),"detail image exists in data/");
    }
    Check(ClassifyMaterial("GRASS_0","",false,true).detail==SurfaceDetail::NONE,"map materials keep their own fallback");
    Check(ClassifyMaterial("cockpit_above","textures/FULL-SIZE-A320-CRT-CFM-EIS-OVERHEAD.png",true,false).detail==
          SurfaceDetail::PLASTIC,"flat-looking cockpit frame gets grain over its image");
    const auto skin=ClassifyMaterial("Exterior_continuous_blue","textures/Exterior_white_navy.png",true,false);
    Check(skin.detail==SurfaceDetail::LIVERY,"the outer skin (also the cockpit frame) gets a faint metal detail");
    Check(ClassifyMaterial("main_panel","textures/FULL-SIZE-MAIN-PANEL-CRT.png",true,false).detail==
          SurfaceDetail::NONE,"other imaged aircraft materials stay as they are");

    // Map naming rules cannot accidentally reclassify aircraft meshes.
    for(const char* name:{"Exterior_corrected","MAT_13_1","TAXIWAY_CENTER_MARKING_0"}) {
        const auto aircraft=ClassifyMaterial(name,"textures/runway_centerline_stripes.png",true,false);
        Check(aircraft.layer==MaterialLayer::BASE,"aircraft images remain base geometry");
        Check(aircraft.procedural==ProceduralSurface::NONE,"aircraft mapped texture remains unchanged");
    }
    const auto lower=ClassifyMaterial("mat_13_1","TEXTURES/RUNWAY_CENTERLINE_STRIPES.PNG",true,true);
    Check(lower.layer==MaterialLayer::DECAL,"classification handles case consistently");
    // AI-assisted: coplanar layers measured in the export (same Y=0) get an
    // ordered depth priority (docs/zfighting.md): grass farthest back, then
    // earth/scrub, sand/water patches, stone pavements, asphalt, surfaces.
    const auto depth=[](const char* name,const char* image){
        return ClassifyMaterial(name,image,image[0]!=0,true).depth;
    };
    Check(depth("GRASS_0","textures/Ground003_Color.jpg")==DepthPriority::GRASS,"grass is the park background");
    Check(depth("EARTH_0","")==DepthPriority::BARE_GROUND,"earth fields and paths lie over grass");
    Check(depth("SCRUB_0","")==DepthPriority::BARE_GROUND,"scrub lies over grass");
    Check(depth("SAND_0","")==DepthPriority::GROUND_PATCH,"sand circles lie over grass and earth");
    Check(depth("WATER_0","")==DepthPriority::GROUND_PATCH,"water lies under roads crossing it");
    Check(depth("UNHEWN_COBBLESTONE_0","")==DepthPriority::COBBLESTONE,"cobblestone is the lowest pavement");
    Check(depth("CONCRETE_0","")==DepthPriority::CONCRETE,"concrete is a paved area");
    Check(depth("PAVING_STONE_0","")==DepthPriority::CONCRETE,"paving stone is a paved area");
    Check(depth("SETT_0","")==DepthPriority::SETT,"sett lies over concrete and cobblestone");
    Check(depth("GRASS_PAVER_0","")==DepthPriority::SETT,"grass paver is pavement, not grass");
    Check(depth("ASPHALT_0","textures/Asphalt010_Color.png")==DepthPriority::ASPHALT,"roads cross over paved areas");
    // Every pair of ground materials measured overlapping on the same plane
    // (whole map) must be ordered, otherwise the pair z-fights.
    const char* overlapping[][2]={
        {"ASPHALT_0","GRASS_0"},{"EARTH_0","GRASS_0"},{"ASPHALT_0","CONCRETE_0"},
        {"CONCRETE_0","GRASS_0"},{"GRASS_0","SCRUB_0"},{"ASPHALT_0","WATER_0"},
        {"GRASS_0","SAND_0"},{"ASPHALT_0","SETT_0"},{"GRASS_0","SCREE_0"},
        {"GRASS_0","WATER_0"},{"GRASS_0","SETT_0"},{"ASPHALT_0","EARTH_0"},
        {"ASPHALT_0","PAVING_STONE_0"},{"SETT_0","UNHEWN_COBBLESTONE_0"},
        {"EARTH_0","SAND_0"},{"CONCRETE_0","WATER_0"},{"SCRUB_0","SETT_0"},
        {"GRASS_0","PAVING_STONE_0"},{"ASPHALT_0","UNHEWN_COBBLESTONE_0"},
        {"ASPHALT_0","SCRUB_0"},{"CONCRETE_0","SETT_0"},{"PAVING_STONE_0","SETT_0"},
        {"PAVING_STONE_0","WATER_0"},{"ASPHALT_0","SAND_0"},
        {"PAVING_STONE_0","UNHEWN_COBBLESTONE_0"}};
    for(const auto& pair:overlapping)
        Check(depth(pair[0],"")!=depth(pair[1],""),"overlapping ground materials have distinct depth priorities");
    Check(depth("MAT_13_0","textures/Asphalt010_Color.png")==DepthPriority::SURFACE,"runway base wins over apron asphalt");
    Check(depth("RED_ROAD_MARKING_0","")==DepthPriority::SURFACE,"bike lane wins over asphalt");
    Check(depth("ROAD_MARKING_DASHED_0","textures/Asphalt010_Color.png")==DepthPriority::SURFACE,"lane base wins over asphalt");
    Check(depth("SANDSTONE_0","")==DepthPriority::SURFACE,"sandstone walls are not ground");
    Check(depth("ROOF_DEFAULT_0","")==DepthPriority::SURFACE,"roofs keep the default depth");
    Check(ClassifyMaterial("grass","",false,false).depth==DepthPriority::SURFACE,"aircraft materials are never offset");
    Check(depth("TAXIWAY_CENTER_MARKING_0","")==DepthPriority::SURFACE,"decals keep their own pass offset");
    // AI-assisted: only the map's tree billboards sway in the wind.
    Check(ClassifyMaterial("TREE_BILLBOARD_BROAD_LEAVED_0","textures/arbaro_tree_broad_leaved.png",true,true).sway,"broad-leaved trees sway");
    Check(ClassifyMaterial("TREE_BILLBOARD_CONIFEROUS_0","textures/arbaro_tree_coniferous.png",true,true).sway,"coniferous trees sway");
    Check(!ClassifyMaterial("GRASS_0","textures/Ground003_Color.jpg",true,true).sway,"grass does not sway");
    Check(!ClassifyMaterial("METAL_FENCE_0","",false,true).sway,"fences do not sway");
    Check(!ClassifyMaterial("tree","",false,false).sway,"aircraft materials never sway");
    Check(ClassifyMaterial("TREE_BILLBOARD_BROAD_LEAVED_0","textures/arbaro_tree_broad_leaved.png",true,true).layer==
          MaterialLayer::BASE,"tree billboards are cutout geometry, not paint decals");
    std::cout<<"PASS: "<<checks<<" material policy checks\n";
    return EXIT_SUCCESS;
}
