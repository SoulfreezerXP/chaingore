#pragma once
#include <vector>
#include "engine/Model3D.h"
#include "engine/TextureStore.h"

namespace game
{
struct SceneAssets
{
  engine::TextureStore textures;
  std::vector<engine::ModelRef> models;
  std::vector<engine::Material> surfaces;
  [[nodiscard]] auto load() -> bool;
};
}  // namespace game
