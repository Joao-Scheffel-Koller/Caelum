#include "render/ModelRenderer.hpp"
#include "collision/CollisionWorld.hpp"
#include "render/MapClip.hpp"
#include <tiny_obj_loader.h>
#include <stb_image.h>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <limits>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <cctype>
#include <tuple>
#include <memory>
#include <utility>

namespace {
std::string Directory(const std::string& path) {
    const auto i=path.find_last_of("/\\");
    return i==std::string::npos ? "" : path.substr(0,i+1);
}
std::string Join(const std::string& base,const std::string& file) {
    if (file.empty() || file[0]=='/' || file.find(':')!=std::string::npos) return file;
    return base+file;
}
using Vertex=RenderVertex;
float MaxAnisotropy() {
    GLint count=0;glGetIntegerv(GL_NUM_EXTENSIONS,&count);
    for(GLint i=0;i<count;++i) {
        const char* extension=reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS,GLuint(i)));
        if(std::strcmp(extension,"GL_EXT_texture_filter_anisotropic")==0 ||
           std::strcmp(extension,"GL_ARB_texture_filter_anisotropic")==0) {
            GLfloat maximum=1;glGetFloatv(0x84FF,&maximum);
            return std::min(maximum,8.0f);
        }
    }
    return 1.0f;
}
// Manifest schema is deliberately fixed: no general-purpose JSON parser needed.
std::string StringValue(const std::string& line) {
    const auto start=line.find('"',line.find(':')+1);
    const auto end=line.find('"',start+1);
    if(start==std::string::npos||end==std::string::npos) throw std::runtime_error("Invalid manifest string");
    return line.substr(start+1,end-start-1);
}
}


namespace {
struct PreparedModel {
    glm::vec3 min,max;
    std::vector<tinyobj::material_t> materials;
    std::map<int,std::vector<Vertex>> grouped;
    // AI-assisted (docs/propeller.md): faces of the OBJ objects asked to be
    // split (e.g. propeller blades, spinner), one group per piece, grouped by
    // material like the rest.
    struct Piece {glm::vec3 min,max;std::map<int,std::vector<Vertex>> grouped;};
    std::vector<Piece> pieces;
    // AI-assisted (docs/trees.md): one entry per map tree (position, size,
    // kind). Only TreeRenderer (3D trees, currently switched off) uses it; the
    // billboards themselves are drawn with the rest of the chunk.
    std::vector<trees::Tree> trees;
};

PreparedModel PrepareModel(const std::string& path,bool map,collision::CollisionWorld* physicalWorld,
                           const std::vector<std::vector<std::string>>& splitPieces={},
                           const mapclip::Rect* clip=nullptr) {
    tinyobj::attrib_t attributes;
    std::vector<tinyobj::shape_t> shapes;
    PreparedModel result;
    auto& materials=result.materials;
    std::string warning,error,base=Directory(path);
    if(!tinyobj::LoadObj(&attributes,&shapes,&materials,&warning,&error,path.c_str(),base.c_str(),true))
        throw std::runtime_error(path+": "+error);
    result.min=glm::vec3(std::numeric_limits<float>::max());
    result.max=glm::vec3(std::numeric_limits<float>::lowest());
    result.pieces.resize(splitPieces.size());
    for(auto& piece:result.pieces){piece.min=result.min;piece.max=result.max;}
    std::vector<std::string> missing;
    for(const auto& names:splitPieces)for(const auto& name:names)missing.push_back(name);
    // Reuse the OBJ read: the physical world retains positions/material kinds,
    // while GPU batches retain normals/UVs. Neither depends on camera visibility.
    std::vector<collision::WorldTriangle> physical;
    std::vector<collision::GeometryKind> kinds;
    std::vector<bool> conifer;
    if(physicalWorld||map)for(const auto& material:materials) {
        const auto policy=ClassifyMaterial(material.name,material.diffuse_texname,!material.diffuse_texname.empty(),map);
        kinds.push_back(collision::ClassifyCollisionMaterial(material.name,material.diffuse_texname,
                                                            policy.layer==MaterialLayer::DECAL));
        std::string name=material.name+material.diffuse_texname;
        std::transform(name.begin(),name.end(),name.begin(),[](unsigned char c){return char(std::tolower(c));});
        conifer.push_back(name.find("conifer")!=std::string::npos);
    }
    struct Tree {glm::dvec3 base{0};double height=0,width=0;bool conifer=false;};
    std::map<std::tuple<long long,long long,long long,long long>,Tree> treeMap;
    for(const auto& shape:shapes) {
        // tinyobj names each shape after its "o"/"g" line.
        PreparedModel::Piece* piece=nullptr;
        for(size_t i=0;i<splitPieces.size();++i)
            if(std::find(splitPieces[i].begin(),splitPieces[i].end(),shape.name)!=splitPieces[i].end())
                piece=&result.pieces[i];
        if(piece)missing.erase(std::remove(missing.begin(),missing.end(),shape.name),missing.end());
        auto& grouped=piece?piece->grouped:result.grouped;
        glm::vec3& low=piece?piece->min:result.min;
        glm::vec3& high=piece?piece->max:result.max;
        size_t offset=0;
        for(size_t face=0;face<shape.mesh.num_face_vertices.size();++face) {
            const int count=shape.mesh.num_face_vertices[face];
            if(count!=3)throw std::runtime_error("Non-triangulated mesh: "+path);
            int id=shape.mesh.material_ids[face];
            Vertex triangle[3];
            for(int corner=0;corner<3;++corner) {
                auto index=shape.mesh.indices[offset+corner];
                Vertex& v=triangle[corner];
                v.position=glm::vec3(attributes.vertices[3*index.vertex_index],attributes.vertices[3*index.vertex_index+1],attributes.vertices[3*index.vertex_index+2]);
                v.normal=glm::vec3(0);
                if(index.normal_index>=0)v.normal=glm::vec3(attributes.normals[3*index.normal_index],attributes.normals[3*index.normal_index+1],attributes.normals[3*index.normal_index+2]);
                v.uv=index.texcoord_index<0?glm::vec2(0):glm::vec2(attributes.texcoords[2*index.texcoord_index],attributes.texcoords[2*index.texcoord_index+1]);
            }
            glm::vec3 normal=glm::cross(triangle[1].position-triangle[0].position,triangle[2].position-triangle[0].position);
            normal=glm::dot(normal,normal)>1e-12f?glm::normalize(normal):glm::vec3(0,1,0);
            const auto kind=id>=0&&size_t(id)<kinds.size()?kinds[id]:collision::GeometryKind::Solid;
            if(kind==collision::GeometryKind::Tree) {
                // Each triangle of an OSM tree billboard spans the quad's
                // bounds. Crossed quads share a center and become one tree,
                // used for the collision proxy (and by the unused 3D trees).
                const glm::dvec3 low=glm::min(glm::dvec3(triangle[0].position),glm::min(glm::dvec3(triangle[1].position),glm::dvec3(triangle[2].position)));
                const glm::dvec3 high=glm::max(glm::dvec3(triangle[0].position),glm::max(glm::dvec3(triangle[1].position),glm::dvec3(triangle[2].position)));
                const auto center=(low+high)*.5;
                const double height=high.y-low.y,width=std::max(high.x-low.x,high.z-low.z);
                // AI-assisted (docs/map-edges.md): a tree is kept or dropped
                // whole, by its centre, never cut at the edge of the map.
                if(clip&&!clip->Contains(glm::vec3(center))) {offset+=3;continue;}
                if(height>.1&&width>.1) {
                    const auto key=std::make_tuple(std::llround(center.x*10),std::llround(center.z*10),
                                                  std::llround(low.y*10),std::llround(height*10));
                    auto& tree=treeMap[key];tree.base=glm::dvec3(center.x,low.y,center.z);
                    tree.height=std::max(tree.height,height);tree.width=std::max(tree.width,width);
                    tree.conifer=size_t(id)<conifer.size()&&conifer[id];
                }
                // AI-assisted (docs/trees.md): the billboard itself is drawn as
                // before the 3D trees, in the chunk's batches, with the wind of
                // shader_vertex.glsl (MaterialPolicy::sway).
            }
            // AI-assisted (docs/map-edges.md): cut the triangle at the edge of
            // the map's ground; parts outside are dropped (Sutherland-Hodgman).
            // Trees were already kept or dropped whole above, so they are not cut.
            std::vector<mapclip::Vertex> kept;
            {
                mapclip::Vertex source[3];
                for(int corner=0;corner<3;++corner)
                    source[corner]={triangle[corner].position,triangle[corner].normal,triangle[corner].uv};
                if(clip&&kind!=collision::GeometryKind::Tree)mapclip::ClipTriangle(source,*clip,kept);
                else kept.assign(source,source+3);
            }
            for(size_t first=0;first+2<kept.size();first+=3) {
                Vertex part[3];
                for(int corner=0;corner<3;++corner) {
                    const auto& v=kept[first+corner];
                    part[corner].position=v.position;part[corner].normal=v.normal;part[corner].uv=v.uv;
                    low=glm::min(low,v.position);high=glm::max(high,v.position);
                }
                if(physicalWorld) {
                    auto physicalKind=kind;
                    // CONCRETE also appears in buildings: only a horizontal apron
                    // at the map's ground level is support, not an elevated roof.
                    if(kind==collision::GeometryKind::Solid&&id>=0&&size_t(id)<materials.size()&&
                       materials[id].name.compare(0,8,"CONCRETE")==0&&std::abs(normal.y)>.95f&&
                       std::abs(part[0].position.y)<.05f&&std::abs(part[1].position.y)<.05f&&
                       std::abs(part[2].position.y)<.05f)physicalKind=collision::GeometryKind::Ground;
                    // Trees collide through the proxy appended after the loop.
                    if(physicalKind!=collision::GeometryKind::Tree&&physicalKind!=collision::GeometryKind::Ignore) {
                        collision::WorldTriangle face;
                        face.a=part[0].position;face.b=part[1].position;face.c=part[2].position;
                        face.surface=physicalKind==collision::GeometryKind::Ground?collision::Surface::Ground:
                                     physicalKind==collision::GeometryKind::Water?collision::Surface::Water:collision::Surface::Solid;
                        physical.push_back(face);
                    }
                }
                // Repeating textures are invariant under a shared integer UV shift.
                // Keep the original span/derivatives while avoiding huge world UVs.
                if(id>=0 && size_t(id)<materials.size() && !materials[id].diffuse_texopt.clamp) {
                    const glm::vec2 origin(std::floor(part[0].uv.x),std::floor(part[0].uv.y));
                    for(auto& v:part)v.uv-=origin;
                }
                for(auto& v:part) {if(glm::dot(v.normal,v.normal)<1e-12f)v.normal=normal;grouped[id].push_back(v);}
            }
            offset+=3;
        }
    }
    if(physicalWorld) {
        for(const auto& entry:treeMap)collision::AppendTreeProxy(physical,entry.second.base,entry.second.height,entry.second.width);
        physicalWorld->AddChunk(path,std::move(physical));
    }
    if(map)for(const auto& entry:treeMap) {
        trees::Tree tree;
        tree.base=glm::vec3(entry.second.base);
        tree.height=float(entry.second.height);tree.width=float(entry.second.width);
        tree.kind=entry.second.conifer?trees::Kind::Conifer:trees::Kind::Broadleaf;
        result.trees.push_back(tree);
    }
    // A map chunk may lie entirely outside the ground (a power line leaving
    // the extract): it is empty after clipping and simply skipped by LoadMap.
    if(result.grouped.empty()&&!clip)throw std::runtime_error("Empty OBJ: "+path);
    if(!missing.empty())throw std::runtime_error(path+": no object named "+missing.front());
    return result;
}
}

GLuint ModelRenderer::LoadTexture(const std::string& path,const LoadCallbacks& callbacks) {
    auto found=textures.find(path);
    if(found!=textures.end())return found->second;
    struct Image {int width=0,height=0;std::shared_ptr<unsigned char> pixels;};
    auto image=RunLoadCpu(callbacks,[&](){
        Image decoded;int channels;
        stbi_set_flip_vertically_on_load(true);
        decoded.pixels=std::shared_ptr<unsigned char>(stbi_load(path.c_str(),&decoded.width,&decoded.height,&channels,4),stbi_image_free);
        if(!decoded.pixels)throw std::runtime_error("Cannot load texture: "+path);
        return decoded;
    });
    if(callbacks.pump)callbacks.pump();
    GLuint texture;glGenTextures(1,&texture);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glTexImage2D(GL_TEXTURE_2D,0,GL_SRGB8_ALPHA8,image.width,image.height,0,GL_RGBA,GL_UNSIGNED_BYTE,image.pixels.get());
    glGenerateMipmap(GL_TEXTURE_2D);
    textures[path]=texture;
    if(callbacks.pump)callbacks.pump();
    return texture;
}

void ModelRenderer::Upload(std::map<int,std::vector<RenderVertex>>& grouped,const std::vector<tinyobj::material_t>& materials,
                           const std::string& base,bool map,const LoadCallbacks& callbacks,RenderModel& result) {
    for(auto& group:grouped) {
        if(callbacks.pump)callbacks.pump();
        result.batches.emplace_back();
        auto& batch=result.batches.back();
        if(group.first>=0 && size_t(group.first)<materials.size()) {
            const auto& m=materials[group.first];
            batch.material.diffuse=glm::vec3(m.diffuse[0],m.diffuse[1],m.diffuse[2]);
            batch.material.opacity=m.dissolve;
            batch.material.clamp=m.diffuse_texopt.clamp;
            if(!m.diffuse_texname.empty())batch.material.texture=LoadTexture(Join(base,m.diffuse_texname),callbacks);
            batch.material.policy=ClassifyMaterial(m.name,m.diffuse_texname,batch.material.texture!=0,map);
            const auto detail=DetailFor(batch.material.policy.detail);
            if(detail.image)batch.material.detailTexture=LoadTexture(std::string("../../data/")+detail.image,callbacks);
        } else {
            batch.material.policy=ClassifyMaterial("","",false,map);
            const auto detail=DetailFor(batch.material.policy.detail);
            if(detail.image)batch.material.detailTexture=LoadTexture(std::string("../../data/")+detail.image,callbacks);
        }
        UploadBatch(group.second,batch);
        if(callbacks.pump)callbacks.pump();
    }
    glBindVertexArray(0);
}

void ModelRenderer::UploadBatch(const std::vector<RenderVertex>& vertices,RenderBatch& batch) {
    batch.count=GLsizei(vertices.size());
    glm::vec3 low(std::numeric_limits<float>::max()),high(std::numeric_limits<float>::lowest());
    for(const auto& vertex:vertices){low=glm::min(low,vertex.position);high=glm::max(high,vertex.position);}
    batch.center=(low+high)*.5f;
    glGenVertexArrays(1,&batch.vao);glBindVertexArray(batch.vao);
    glGenBuffers(1,&batch.vbo);glBindBuffer(GL_ARRAY_BUFFER,batch.vbo);
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STATIC_DRAW);
    for(GLuint attribute=0;attribute<3;++attribute) {
        const size_t offsets[]={offsetof(Vertex,position),offsetof(Vertex,normal),offsetof(Vertex,uv)};
        glVertexAttribPointer(attribute,attribute==2?2:3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsets[attribute]));
        glEnableVertexAttribArray(attribute);
    }
}

RenderModel ModelRenderer::Load(const std::string& path,bool map,collision::CollisionWorld* physicalWorld,
                                const LoadCallbacks& callbacks,std::vector<trees::Tree>* treesOut,
                                const mapclip::Rect* clip) {
    auto prepared=RunLoadCpu(callbacks,[&](){return PrepareModel(path,map,physicalWorld,{},clip);});
    RenderModel result;result.min=prepared.min;result.max=prepared.max;
    try {
        Upload(prepared.grouped,prepared.materials,Directory(path),map,callbacks,result);
        if(result.batches.empty()&&!clip)throw std::runtime_error("Empty OBJ: "+path);
    } catch(...) {
        glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
        Release(result);throw;
    }
    if(treesOut)*treesOut=std::move(prepared.trees);
    return result;
}

RenderModel ModelRenderer::LoadSplit(const std::string& path,const std::vector<std::vector<std::string>>& pieces,
                                     std::vector<RenderModel>& parts,const LoadCallbacks& callbacks) {
    // AI-assisted (docs/propeller.md): one OBJ read, several models. The
    // objects of pieces[i] go to parts[i], everything else to the returned
    // model; each keeps its own bounds (the caller combines them).
    auto prepared=RunLoadCpu(callbacks,[&](){return PrepareModel(path,false,nullptr,pieces);});
    RenderModel result;result.min=prepared.min;result.max=prepared.max;
    std::vector<RenderModel> split(prepared.pieces.size());
    try {
        const auto base=Directory(path);
        Upload(prepared.grouped,prepared.materials,base,false,callbacks,result);
        for(size_t i=0;i<split.size();++i) {
            split[i].min=prepared.pieces[i].min;split[i].max=prepared.pieces[i].max;
            Upload(prepared.pieces[i].grouped,prepared.materials,base,false,callbacks,split[i]);
            if(split[i].batches.empty())throw std::runtime_error("Empty split of "+path);
        }
        if(result.batches.empty())throw std::runtime_error("Empty split of "+path);
    } catch(...) {
        glBindVertexArray(0);glBindBuffer(GL_ARRAY_BUFFER,0);
        Release(result);for(auto& model:split)Release(model);throw;
    }
    for(auto& model:parts)Release(model);
    parts=std::move(split);
    return result;
}

RenderModel ModelRenderer::CreateDisc(float radius,int segments,const glm::vec3& color) {
    // AI-assisted (docs/propeller.md): flat disc in the YZ plane at the origin,
    // facing +X and -X (two faces 1 mm apart, so both sides are lit).
    std::vector<RenderVertex> vertices;
    const float TwoPi=6.28318531f;
    for(int side=0;side<2;++side) {
        const float x=side?-.0005f:.0005f;
        const glm::vec3 normal(side?-1.0f:1.0f,0,0);
        for(int i=0;i<segments;++i) {
            const float a0=TwoPi*i/segments,a1=TwoPi*(i+1)/segments;
            const glm::vec3 p0(x,radius*std::cos(a0),radius*std::sin(a0));
            const glm::vec3 p1(x,radius*std::cos(a1),radius*std::sin(a1));
            vertices.push_back({glm::vec3(x,0,0),normal,glm::vec2(.5f)});
            vertices.push_back({side?p1:p0,normal,glm::vec2(.5f)});
            vertices.push_back({side?p0:p1,normal,glm::vec2(.5f)});
        }
    }
    RenderModel result;
    result.min=glm::vec3(-.0005f,-radius,-radius);result.max=glm::vec3(.0005f,radius,radius);
    result.batches.emplace_back();
    auto& batch=result.batches.back();
    batch.material.diffuse=color;
    batch.material.policy=ClassifyMaterial("","",false,false);
    const auto detail=DetailFor(batch.material.policy.detail);
    if(detail.image)batch.material.detailTexture=LoadTexture(std::string("../../data/")+detail.image,{});
    UploadBatch(vertices,batch);
    glBindVertexArray(0);
    return result;
}

namespace {
std::vector<std::string> MapFiles(const std::string& manifest) {
    std::ifstream input(manifest);
    if(!input)throw std::runtime_error("Cannot open map manifest: "+manifest);
    std::vector<std::string> result;
    std::string line;bool chunks=false;
    while(std::getline(input,line)) {
        if(line.find("\"chunks\"")!=std::string::npos)chunks=true;
        if(line.find("\"textures\"")!=std::string::npos)break;
        if(chunks&&line.find("\"file\"")!=std::string::npos) {
            const auto file=StringValue(line);
            if(file.size()<4||file.substr(file.size()-4)!=".obj")throw std::runtime_error("Invalid map chunk");
            result.push_back(file);
        }
    }
    if(result.empty())throw std::runtime_error("No map chunks in manifest");
    return result;
}
}
std::size_t ModelRenderer::CountMapChunks(const std::string& manifest) {return MapFiles(manifest).size();}
std::vector<MapChunk> ModelRenderer::LoadMap(const std::string& manifest,const std::function<void(size_t)>& progress,
                                          collision::CollisionWorld* physicalWorld,const LoadCallbacks& callbacks,
                                          const mapclip::Rect* clip) {
    const auto files=MapFiles(manifest);
    std::vector<MapChunk> result;
    result.reserve(files.size());
    try {
        if(callbacks.progress)callbacks.progress(LoadProgress("Cenario",0,files.size()));
        for(const auto& file:files) {
            MapChunk chunk;chunk.file=file;
            chunk.model=Load(Join(Directory(manifest),file),true,physicalWorld,callbacks,&chunk.trees,clip);
            chunk.min=chunk.model.min;chunk.max=chunk.model.max;
            // Entirely outside the ground after clipping (docs/map-edges.md).
            if(!chunk.model.batches.empty()||!chunk.trees.empty()) {
                try {result.push_back(std::move(chunk));}
                catch(...) {Release(chunk.model);throw;}
            }
            std::printf("Map chunk %zu: %s\n",result.size(),file.c_str());std::fflush(stdout);
            if(progress)progress(result.size());
            if(callbacks.progress)callbacks.progress(LoadProgress("Cenario",result.size(),files.size()));
            if(callbacks.pump)callbacks.pump();
        }
    } catch(...) {
        for(auto& chunk:result)Release(chunk.model);
        throw;
    }
    return result;
}

void ModelRenderer::SetProgram(GLuint program) {
    modelUniform=glGetUniformLocation(program,"model");
    colorUniform=glGetUniformLocation(program,"material_diffuse");
    opacityUniform=glGetUniformLocation(program,"material_opacity");
    hasTextureUniform=glGetUniformLocation(program,"has_diffuse_texture");
    textureUniform=glGetUniformLocation(program,"diffuse_texture");
    cameraUniform=glGetUniformLocation(program,"camera_position");
    proceduralUniform=glGetUniformLocation(program,"procedural_surface");
    alphaCutoffUniform=glGetUniformLocation(program,"alpha_cutoff");
    detailKindUniform=glGetUniformLocation(program,"detail_kind");
    detailTextureUniform=glGetUniformLocation(program,"detail_texture");
    detailTileUniform=glGetUniformLocation(program,"detail_tile");
    detailStrengthUniform=glGetUniformLocation(program,"detail_strength");
    windStrengthUniform=glGetUniformLocation(program,"wind_strength");
    windTimeUniform=glGetUniformLocation(program,"wind_time");
    windDirectionUniform=glGetUniformLocation(program,"wind_direction");
    windAmplitudeUniform=glGetUniformLocation(program,"wind_amplitude");
    windFrequencyUniform=glGetUniformLocation(program,"wind_angular_frequency");
    windWavenumberUniform=glGetUniformLocation(program,"wind_wavenumber");
    windFlutterUniform=glGetUniformLocation(program,"wind_flutter");
    windFlutterFrequencyUniform=glGetUniformLocation(program,"wind_flutter_frequency");
    if(!samplers[0]) {
        glGenSamplers(2,samplers);
        const float anisotropy=MaxAnisotropy();
        for(int i=0;i<2;++i) {
            glSamplerParameteri(samplers[i],GL_TEXTURE_WRAP_S,i?GL_CLAMP_TO_EDGE:GL_REPEAT);
            glSamplerParameteri(samplers[i],GL_TEXTURE_WRAP_T,i?GL_CLAMP_TO_EDGE:GL_REPEAT);
            glSamplerParameteri(samplers[i],GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
            glSamplerParameteri(samplers[i],GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            // FONTE: https://registry.khronos.org/OpenGL/extensions/EXT/EXT_texture_filter_anisotropic.txt
            if(anisotropy>1)glSamplerParameterf(samplers[i],0x84FE,anisotropy);
        }
    }
}

void ModelRenderer::SetFrameUniforms(const glm::vec3& camera,RenderPass pass) {
    glUniform3fv(cameraUniform,1,glm::value_ptr(camera));
    glUniform1f(alphaCutoffUniform,pass==RenderPass::Solid?.2f:.001f);
    glUniform1i(textureUniform,0);glUniform1i(detailTextureUniform,1);glActiveTexture(GL_TEXTURE0);
    // AI-assisted wind (docs/wind.md): parameters shared by every batch;
    // wind_strength (SetMaterialUniforms) switches it on only for tree materials.
    glUniform1f(windTimeUniform,windTime);
    glUniform2f(windDirectionUniform,wind.direction.x,wind.direction.y);
    glUniform1f(windAmplitudeUniform,wind.amplitude);
    glUniform1f(windFrequencyUniform,wind.angularFrequency);
    glUniform1f(windWavenumberUniform,wind.wavenumber);
    glUniform1f(windFlutterUniform,wind.flutter);
    glUniform1f(windFlutterFrequencyUniform,wind.flutterFrequency);
}

void ModelRenderer::SetMaterialUniforms(const RenderMaterial& material,float alpha) {
    glUniform3fv(colorUniform,1,glm::value_ptr(material.diffuse));
    glUniform1f(opacityUniform,material.opacity*alpha);
    glUniform1i(hasTextureUniform,material.texture!=0);
    glUniform1i(proceduralUniform,static_cast<int>(material.policy.procedural));
    glUniform1f(windStrengthUniform,material.policy.sway?1.0f:0.0f);   // AI-assisted: docs/wind.md.
    // AI-assisted (docs/surface-detail.md): second image on texture unit 1.
    const bool detail=material.detailTexture!=0;
    glUniform1i(detailKindUniform,detail?static_cast<int>(material.policy.detail):0);
    if(detail) {
        const auto spec=DetailFor(material.policy.detail);
        glUniform1f(detailTileUniform,spec.tileMeters);
        glUniform1f(detailStrengthUniform,spec.strength);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D,material.detailTexture);glBindSampler(1,samplers[0]);
        glActiveTexture(GL_TEXTURE0);
    }
    glBindTexture(GL_TEXTURE_2D,material.texture);glBindSampler(0,samplers[material.clamp?1:0]);
}

void ModelRenderer::Draw(const RenderModel& model,const glm::mat4& transform,const glm::vec3& camera,RenderPass pass,
                         int depthBias,float alpha,bool drawTrees) {
    glUniformMatrix4fv(modelUniform,1,GL_FALSE,glm::value_ptr(transform));
    SetFrameUniforms(camera,pass);
    std::vector<const RenderBatch*> batches;
    for(const auto& batch:model.batches) {
        if(!drawTrees&&batch.material.policy.sway)continue;
        const RenderPass batchPass=batch.material.policy.layer==MaterialLayer::DECAL?RenderPass::Decal:
            batch.material.opacity*alpha<.999f?RenderPass::Transparent:RenderPass::Solid;
        if(batchPass==pass)batches.push_back(&batch);
    }
    // Bounds-center sorting is approximate for intersecting glass surfaces.
    if(pass==RenderPass::Transparent)std::sort(batches.begin(),batches.end(),[&](const RenderBatch* a,const RenderBatch* b){
        glm::vec3 da=glm::vec3(transform*glm::vec4(a->center,1))-camera;
        glm::vec3 db=glm::vec3(transform*glm::vec4(b->center,1))-camera;
        return glm::dot(da,da)>glm::dot(db,db);
    });
    for(const auto* batch:batches) {
        const auto& material=batch->material;
        SetMaterialUniforms(material,alpha);
        if(pass==RenderPass::Solid) {
            // AI-assisted: coplanar layers. glPolygonOffset works in window-depth
            // steps, so the separation holds at any distance (a fixed vertical
            // margin would fail beyond a few hundred meters with near=0.5 m,
            // far=30 km). The order comes from units; the factor term (scaled
            // by the on-screen depth slope) covers grazing angles but is kept
            // small: a large factor pushed distant ground past depth 1.0 near
            // the horizon, so it vanished under buildings (docs/zfighting.md).
            // FONTE: https://wikis.khronos.org/opengl/GLAPI/glPolygonOffset
            const int steps=static_cast<int>(material.policy.depth)+depthBias;
            // glPolygonOffset(factor, units): grass (7) gets factor 1.75, below
            // the 2 of the original three-level scale; units keep 2 per level.
            if(steps>0) {glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(.25f*steps,2.0f*steps);}
            else glDisable(GL_POLYGON_OFFSET_FILL);
        }
        glBindVertexArray(batch->vao);glDrawArrays(GL_TRIANGLES,0,batch->count);
    }
    if(pass==RenderPass::Solid)glDisable(GL_POLYGON_OFFSET_FILL);
    glBindVertexArray(0);
}

void ModelRenderer::DrawInstanced(const RenderModel& model,GLuint instanceBuffer,std::size_t first,std::size_t count,
                                  const glm::vec3& camera) {
    if(count==0)return;
    SetFrameUniforms(camera,RenderPass::Solid);
    glBindBuffer(GL_ARRAY_BUFFER,instanceBuffer);
    for(const auto& batch:model.batches) {
        if(batch.material.policy.layer==MaterialLayer::DECAL||batch.material.opacity<.999f)continue;
        SetMaterialUniforms(batch.material,1.0f);
        glBindVertexArray(batch.vao);
        // A mat4 attribute takes four vec4 locations (3, 4, 5 and 6), one per
        // column. Divisor 1: the attribute advances once per instance, not
        // once per vertex, so every vertex of a tree reads the same matrix.
        for(GLuint column=0;column<4;++column) {
            const GLuint location=3+column;
            glEnableVertexAttribArray(location);
            glVertexAttribPointer(location,4,GL_FLOAT,GL_FALSE,sizeof(glm::mat4),
                reinterpret_cast<void*>(first*sizeof(glm::mat4)+column*sizeof(glm::vec4)));
            glVertexAttribDivisor(location,1);
        }
        glDrawArraysInstanced(GL_TRIANGLES,0,batch.count,GLsizei(count));
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER,0);
}

bool ModelRenderer::Visible(const MapChunk& chunk,const glm::mat4& matrix) const {
    return VisibleBox(chunk.min,chunk.max,matrix);
}

float ModelRenderer::DistanceToBox(const glm::vec3& low,const glm::vec3& high,const glm::vec3& point) {
    return glm::length(point-glm::clamp(point,low,high));
}

bool ModelRenderer::VisibleBox(const glm::vec3& low,const glm::vec3& high,const glm::mat4& matrix) {
    glm::vec4 corners[8];
    for(int i=0;i<8;++i)corners[i]=matrix*glm::vec4(i&1?high.x:low.x,i&2?high.y:low.y,i&4?high.z:low.z,1);
    for(int axis=0;axis<3;++axis)for(int sign:{-1,1}) {
        bool outside=true;
        for(const auto& c:corners)if(sign*c[axis]<=c.w){outside=false;break;}
        if(outside)return false;
    }
    return true;
}

void ModelRenderer::Release(RenderModel& model) {
    for(auto& batch:model.batches){glDeleteBuffers(1,&batch.vbo);glDeleteVertexArrays(1,&batch.vao);}
    model.batches.clear();
}
ModelRenderer::~ModelRenderer() {
    for(const auto& item:textures)glDeleteTextures(1,&item.second);
    if(samplers[0])glDeleteSamplers(2,samplers);
}
