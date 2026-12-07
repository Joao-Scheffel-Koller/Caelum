#include "render/TreeRenderer.hpp"
#include <glm/gtc/type_ptr.hpp>
#include <cstdio>
#include <stdexcept>

// FONTE: shader loading/linking helpers supplied by the professor in src/main.cpp.
GLuint LoadShader_Vertex(const char*);
GLuint LoadShader_Fragment(const char*);
GLuint CreateGpuProgram(GLuint,GLuint);

namespace {
const float NearCell=100.0f;    // metres, matched to LodDistance
const float FarCell=1000.0f;
const char* NearFiles[2]={"../../data/trees/broadleaf.obj","../../data/trees/conifer.obj"};
const char* FarFiles[2]={"../../data/trees/broadleaf_far.obj","../../data/trees/conifer_far.obj"};
}

TreeRenderer::~TreeRenderer() {
    for(auto& model:nearModels)renderer.Release(model);
    for(auto& model:farModels)renderer.Release(model);
    if(nearBuffer)glDeleteBuffers(1,&nearBuffer);
    if(farBuffer)glDeleteBuffers(1,&farBuffer);
    if(program)glDeleteProgram(program);
}

GLuint TreeRenderer::Upload(const std::vector<trees::Tree>& trees) {
    std::vector<glm::mat4> matrices;
    matrices.reserve(trees.size());
    for(const auto& tree:trees)matrices.push_back(trees::InstanceMatrix(tree));
    GLuint buffer=0;
    glGenBuffers(1,&buffer);
    glBindBuffer(GL_ARRAY_BUFFER,buffer);
    glBufferData(GL_ARRAY_BUFFER,matrices.size()*sizeof(glm::mat4),matrices.data(),GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER,0);
    return buffer;
}

void TreeRenderer::Load(std::vector<MapChunk>& chunks,const LoadCallbacks& callbacks) {
    if(program)throw std::logic_error("Trees already loaded");
    program=CreateGpuProgram(LoadShader_Vertex("../../src/render/shaders/tree_vertex.glsl"),
                             LoadShader_Fragment("../../src/render/shaders/shader_fragment.glsl"));
    viewUniform=glGetUniformLocation(program,"view");
    projectionUniform=glGetUniformLocation(program,"projection");
    lodDistanceUniform=glGetUniformLocation(program,"lod_distance");
    lodFarUniform=glGetUniformLocation(program,"lod_far");
    glUseProgram(program);
    renderer.SetProgram(program);
    for(int kind=0;kind<2;++kind) {
        nearModels[kind]=renderer.Load(NearFiles[kind],false,nullptr,callbacks);
        farModels[kind]=renderer.Load(FarFiles[kind],false,nullptr,callbacks);
    }
    std::vector<trees::Tree> all;
    for(auto& chunk:chunks) {
        all.insert(all.end(),chunk.trees.begin(),chunk.trees.end());
        std::vector<trees::Tree>().swap(chunk.trees);
    }
    count=all.size();
    std::vector<trees::Tree> byFarCell=all;
    nearGroups=trees::GroupByCell(all,NearCell);
    farGroups=trees::GroupByCell(byFarCell,FarCell);
    nearBuffer=Upload(all);
    farBuffer=Upload(byFarCell);
    std::printf("Trees: %zu instances in %zu near and %zu far cells.\n",count,nearGroups.size(),farGroups.size());
    std::fflush(stdout);
}

void TreeRenderer::Draw(const glm::mat4& view,const glm::mat4& projection,const glm::vec3& camera,
                        const WindParameters& wind,float windTime) {
    if(!program||count==0)return;
    glUseProgram(program);
    glUniformMatrix4fv(viewUniform,1,GL_FALSE,glm::value_ptr(view));
    glUniformMatrix4fv(projectionUniform,1,GL_FALSE,glm::value_ptr(projection));
    glUniform1f(lodDistanceUniform,LodDistance);
    renderer.SetWind(wind,windTime);
    const glm::mat4 viewProjection=projection*view;
    // The shader keeps or drops each instance; here whole cells are skipped
    // when they are outside the view or entirely on the other side of the
    // level-of-detail distance (measured to the box, a conservative test).
    glUniform1i(lodFarUniform,0);
    for(const auto& group:nearGroups) {
        if(trees::MinDistance(camera,group.min,group.max)>=LodDistance)continue;
        if(!ModelRenderer::VisibleBox(group.min,group.max,viewProjection))continue;
        renderer.DrawInstanced(nearModels[int(group.kind)],nearBuffer,group.first,group.count,camera);
    }
    glUniform1i(lodFarUniform,1);
    for(const auto& group:farGroups) {
        if(trees::MaxDistance(camera,group.min,group.max)<LodDistance)continue;
        if(trees::MinDistance(camera,group.min,group.max)>DrawDistance)continue;
        if(!ModelRenderer::VisibleBox(group.min,group.max,viewProjection))continue;
        renderer.DrawInstanced(farModels[int(group.kind)],farBuffer,group.first,group.count,camera);
    }
}
