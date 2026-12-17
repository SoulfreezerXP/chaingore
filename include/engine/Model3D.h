#pragma once
#include <cstddef>
#include <cstdint>
#include <glm/vec4.hpp>
#include <memory>
#include <string>
#include <vector>

#include "engine/Mesh3D.h"
#include "engine/TextureStore.h"

namespace engine
{
enum class AlphaMode : std::uint8_t
{
  Opaque,
  Mask,
  Blend
};
struct Material
{
  TextureRef albedo;
  TextureRef normalMap;
  glm::vec4 baseColor{ 1.0F };
  float alphaCutoff{ .5F };
  float normalScale{ 1.F };
  bool clampU{};
  bool clampV{};
  AlphaMode alphaMode{ AlphaMode::Opaque };
};
struct ModelMesh
{
  Mesh3D geometry;
  Material material;
};
struct Model3D
{
  std::size_t id{};
  std::string name;
  std::vector<ModelMesh> meshes;
};
using ModelRef = std::shared_ptr<const Model3D>;
}  // namespace engine
