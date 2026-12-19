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
enum class TextureProjection : std::uint8_t
{
  Mesh,
  World,
  Ground,
  Scaled
};
enum class RenderTechnique : std::uint8_t
{
  Lit,
  Terrain,
  VerticalBlend,
  Flame,
  Smoke,
  Glass,
  Stain
};
// Logical image coordinates, independent of atlas placement.
struct TextureMapping
{
  TextureProjection projection{ TextureProjection::Mesh };
  float frequency{ 1.F };
  glm::vec4 uvTransform{ 0, 0, 1, 1 }; // offset.xy, scale.zw
  bool clampU{};
  bool clampV{};
};
struct MaterialLayer
{
  TextureRef colorTexture;
  TextureRef normalTexture;
  float normalScale{ 1.F };
  TextureRef blendMaskTexture;
  float blendWeight{ 1.F };
  TextureMapping textureMapping;
  TextureMapping blendMaskMapping;
};
struct Material
{
  glm::vec4 color{ 1.F };
  // Layer zero defines coverage; later layers blend surface color and normals.
  std::vector<MaterialLayer> layers{ MaterialLayer{} };
  AlphaMode alphaMode{ AlphaMode::Opaque };
  float alphaCutoff{ .5F };
  float keyLightSpecularStrength{ .075F };
  float pointLightSpecularStrength{ .12F };
  RenderTechnique renderTechnique{ RenderTechnique::Lit };
  std::optional<MaterialID> sideMaterialId;
  // Only used by the procedural terrain technique.
  glm::vec2 terrainBlendFade{ 0, 1 };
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
