#pragma once

#include <string>
#include <vector>

namespace engine
{
struct StaticMeshPart
{
  std::string material;
  bool vertexColors{};
  std::vector<float> vertices;
};

[[nodiscard]] auto loadStaticMesh(const char* path) -> std::vector<StaticMeshPart>;
} // namespace engine
