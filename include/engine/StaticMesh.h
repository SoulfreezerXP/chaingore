#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <string>
#include <vector>

namespace engine
{
// CPU-side mesh representation, independent of graphics and physics APIs.
// Vertices form a triangle list in engine coordinates.
struct StaticMeshVertex
{
  glm::vec3 position{};
  glm::vec3 normal{ 0.0F, 0.0F, 1.0F };
  glm::vec2 uv{};
  glm::vec4 color{ 1.0F };
};

struct StaticMeshPart
{
  std::string material;
  glm::vec4 baseColor{ 1.0F };
  bool hasTexCoords{};
  bool hasVertexColors{};
  bool hasBaseColorTexture{};
  std::vector<StaticMeshVertex> vertices;
};

[[nodiscard]] auto loadStaticMesh( const char* path ) -> std::vector<StaticMeshPart>;
}  // namespace engine
