#pragma once

#include <cstdint>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <vector>

namespace engine
{
// CPU-side mesh representation, independent of graphics and physics APIs.
// Vertices use engine coordinates; empty indices denote a triangle list.
struct Vertex3D
{
  glm::vec3 position{};
  glm::vec3 normal{ 0.0F, 0.0F, 1.0F };
  glm::vec2 uv{};
  glm::vec4 color{ 1.0F };
};

struct SkinWeights
{
  glm::uvec4 joints{};
  glm::vec4 weights{};
};

struct Mesh3D
{
  bool hasTexCoords{};
  bool hasVertexColors{};

  std::vector<Vertex3D> vertices;
  std::vector<std::uint32_t> indices;
  std::vector<SkinWeights> skinWeights{};
};

}  // namespace engine
