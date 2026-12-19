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
struct Material
{
  TextureRef primaryColorTexture;
  TextureRef primaryNormalTexture;
  // RGBA multiplier of the primary color, before surface blending.
  glm::vec4 baseColorFactor{ 1.0F };
  float alphaCutoff{ .5F };
  glm::vec4 uvTransform{ 0, 0, 1, 1 };
  TextureProjection textureProjection{};
  RenderTechnique renderTechnique{};
  float textureFrequency{ 1.F };
  // The current shader uses separate strengths for key and point lights.
  float keyLightSpecularStrength{ .075F };
  float pointLightSpecularStrength{ .12F };
  std::optional<MaterialID> sideMaterialId;
  TextureRef secondaryColorTexture;
  TextureRef secondaryNormalTexture;
  TextureRef blendMaskTexture;
  // Mapping parameters for the existing terrain/vertical blend techniques.
  // XY: offset in source coordinates; ZW: span. Fade is in world units.
  glm::vec4 blendMaskMapping{ 0, 0, 1, 1 };
  glm::vec2 terrainBlendFade{ 0, 1 };
  float secondaryNormalScale{ 1.F };
  float primaryNormalScale{ 1.F };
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
