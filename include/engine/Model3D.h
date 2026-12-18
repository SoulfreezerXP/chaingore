#pragma once
#include <cstddef>
#include <cstdint>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/Mesh3D.h"
#include "engine/Skeleton.h"
#include "engine/TextureStore.h"

namespace engine
{
using MaterialID = std::uint32_t;

enum class AlphaMode : std::uint8_t
{
  Opaque,
  Mask,
  Blend
};
enum class Projection : std::uint8_t
{
  Mesh,
  World,
  Ground,
  Scaled
};
enum class Technique : std::uint8_t
{
  Lit,
  Terrain,
  VerticalBlend,
  Flame,
  Smoke,
  Glass,
  Stain
};
struct Material
{
  TextureRef albedo;
  TextureRef normalMap;
  glm::vec4 baseColor{ 1.0F };
  float alphaCutoff{ .5F };
  glm::vec4 uv{ 0, 0, 1, 1 };
  Projection projection{};
  Technique technique{};
  float frequency{ 1.F };
  float gloss{ .075F };
  float specular{ .12F };
  std::optional<MaterialID> side;
  TextureRef secondary;
  TextureRef secondaryNormal;
  TextureRef mask;
  // Mapping parameters for the existing terrain/vertical blend techniques.
  // XY: offset in source coordinates; ZW: span. Fade is in world units.
  glm::vec4 maskMapping{ 0, 0, 1, 1 };
  glm::vec2 blendFade{ 0, 1 };
  float secondaryStrength{ 1.F };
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
struct ModelBounds
{
  glm::vec3 minimum{};
  glm::vec3 maximum{};
};
struct Model3D
{
  std::size_t id{};
  std::string name;
  std::vector<ModelMesh> meshes;
  std::optional<ModelBounds> bounds{};
  std::optional<Skeleton> skeleton{};
};
using ModelRef = std::shared_ptr<const Model3D>;
}  // namespace engine
