#ifndef CAELUM_TREE_RENDERER_HPP
#define CAELUM_TREE_RENDERER_HPP
// AI-assisted (docs/trees.md): draws the map's trees as instances of two 3D
// tree meshes (near) and of two billboards (far). One Model matrix per tree,
// all in GPU buffers built once after the map is loaded.
#include "render/ModelRenderer.hpp"
#include "render/TreeField.hpp"
#include <vector>

class TreeRenderer {
public:
    // Trees closer than this (metres, to the middle of the tree) use the 3D
    // mesh. Was 500 m; 100 m keeps the 3D trees around the aircraft at about a
    // twenty-fifth of the cost (area ratio (100/500)^2) on weaker notebooks.
    static constexpr float LodDistance=100.0f;
    // Billboard cells farther than this (box distance) are not drawn at all:
    // the fog (shader_fragment.glsl) already hides them. Same 3 km as the
    // teste-distancia branch used for the map's own billboards.
    static constexpr float DrawDistance=3000.0f;
    ~TreeRenderer();
    // Loads the meshes and the shader, then copies every chunk's trees into the
    // instance buffers (the chunks' tree lists are emptied).
    void Load(std::vector<MapChunk>& chunks,const LoadCallbacks& callbacks={});
    // Uses its own program; the caller must glUseProgram its own afterwards.
    void Draw(const glm::mat4& view,const glm::mat4& projection,const glm::vec3& camera,
              const WindParameters& wind,float windTime);
    std::size_t Count() const {return count;}
private:
    ModelRenderer renderer;          // Its own textures and uniform locations.
    GLuint program=0;
    GLint viewUniform=-1,projectionUniform=-1,lodDistanceUniform=-1,lodFarUniform=-1;
    RenderModel nearModels[2],farModels[2];   // Indexed by trees::Kind.
    // The same matrices twice, in two orders: small cells for the 3D trees
    // (few drawn, tested finely) and large cells for the billboards (all the
    // rest, few draw calls).
    GLuint nearBuffer=0,farBuffer=0;
    std::vector<trees::Group> nearGroups,farGroups;
    std::size_t count=0;
    static GLuint Upload(const std::vector<trees::Tree>& trees);
};
#endif
