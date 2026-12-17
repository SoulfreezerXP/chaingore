#include "engine/StaticMesh.h"

#include <cgltf.h>
#include <array>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <glm/geometric.hpp>
#include <glm/matrix.hpp>
#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace engine
{
namespace
{
auto appendPrimitive(const cgltf_primitive& primitive, const glm::mat4& world,
                     std::vector<StaticMeshPart>& output) -> bool
{
  if (primitive.type!=cgltf_primitive_type_triangles) return false;
  const auto* positions=cgltf_find_accessor(&primitive,cgltf_attribute_type_position,0);
  const auto* normals=cgltf_find_accessor(&primitive,cgltf_attribute_type_normal,0);
  const auto* uvs=cgltf_find_accessor(&primitive,cgltf_attribute_type_texcoord,0);
  const auto* colors=cgltf_find_accessor(&primitive,cgltf_attribute_type_color,0);
  if (positions==nullptr || normals==nullptr || (uvs==nullptr && colors==nullptr)) return false;
  if (positions->count!=normals->count ||
      (uvs!=nullptr && positions->count!=uvs->count) ||
      (colors!=nullptr && (positions->count!=colors->count ||
        (colors->type!=cgltf_type_vec3 && colors->type!=cgltf_type_vec4)))) return false;
  const auto count=primitive.indices!=nullptr ? primitive.indices->count : positions->count;
  if (count==0 || count%3U!=0U || count>3000000U) return false;
  const glm::mat3 linear{world};
  if (std::abs(glm::determinant(linear))<1.e-8F) return false;
  const auto normalMatrix=glm::transpose(glm::inverse(linear));
  StaticMeshPart part{.material=primitive.material!=nullptr && primitive.material->name!=nullptr
    ? std::string{primitive.material->name} : std::string{},.vertexColors=colors!=nullptr,.vertices={}};
  part.vertices.reserve(count*(part.vertexColors?11U:8U));
  for (cgltf_size i=0;i<count;++i)
  {
    const auto index=primitive.indices!=nullptr ? cgltf_accessor_read_index(primitive.indices,i) : i;
    if (index>=positions->count) return false;
    std::array<float,3> p{};
    std::array<float,3> n{};
    std::array<float,2> uv{};
    if (cgltf_accessor_read_float(positions,index,p.data(),p.size())==0 ||
        cgltf_accessor_read_float(normals,index,n.data(),n.size())==0 ||
        (uvs!=nullptr && cgltf_accessor_read_float(uvs,index,uv.data(),uv.size())==0)) return false;
    const auto position=world*glm::vec4{p.at(0),p.at(1),p.at(2),1.0F};
    const auto transformed=normalMatrix*glm::vec3{n.at(0),n.at(1),n.at(2)};
    if (glm::dot(transformed,transformed)<1.e-10F) return false;
    const auto normal=glm::normalize(transformed);
    // glTF Y-up, OpenGL world Z-up; image upload flips the V coordinate.
    part.vertices.insert(part.vertices.end(),{position.x,-position.z,position.y,
      normal.x,-normal.z,normal.y,uv.at(0),1.0F-uv.at(1)});
    if (colors!=nullptr)
    {
      std::array<float,4> color{};
      if (cgltf_accessor_read_float(colors,index,color.data(),color.size())==0) return false;
      part.vertices.insert(part.vertices.end(),{color.at(0),color.at(1),color.at(2)});
    }
  }
  output.push_back(std::move(part));
  return true;
}

auto appendNode(const cgltf_node& node, std::vector<StaticMeshPart>& output) -> bool
{
  if (node.skin!=nullptr) return false;
  if (node.mesh!=nullptr)
  {
    std::array<float,16> transform{};
    cgltf_node_transform_world(&node,transform.data());
    const auto world=glm::make_mat4(transform.data());
    for (cgltf_size i=0;i<node.mesh->primitives_count;++i)
    {
      if (!appendPrimitive(node.mesh->primitives[i],world,output)) return false;
    }
  }
  return true;
}
} // namespace

auto loadStaticMesh(const char* path) -> std::vector<StaticMeshPart>
{
  const cgltf_options options{};
  cgltf_data* raw=nullptr;
  if (cgltf_parse_file(&options,path,&raw)!=cgltf_result_success) return {};
  const std::unique_ptr<cgltf_data,decltype(&cgltf_free)> data{raw,&cgltf_free};
  if (data->file_type!=cgltf_file_type_glb ||
      cgltf_load_buffers(&options,data.get(),path)!=cgltf_result_success ||
      cgltf_validate(data.get())!=cgltf_result_success) return {};
  const auto* scene=data->scene;
  if (scene==nullptr && data->scenes_count>0) scene=&data->scenes[0];
  if (scene==nullptr) return {};
  std::vector<StaticMeshPart> parts;
  std::vector<const cgltf_node*> pending;
  pending.reserve(data->nodes_count);
  for (cgltf_size i=0;i<scene->nodes_count;++i)
  {
    pending.push_back(scene->nodes[i]);
  }
  while (!pending.empty())
  {
    const auto* node=pending.back();
    pending.pop_back();
    if (!appendNode(*node,parts))
    {
      std::cerr<<"Unsupported static GLB primitive: "<<path<<'\n';
      return {};
    }
    for (cgltf_size i=0;i<node->children_count;++i)
    {
      pending.push_back(node->children[i]);
    }
  }
  return parts;
}
} // namespace engine
