#pragma once
#include <vector>
#include "engine/Model3D.h"
#include "engine/TextureStore.h"

namespace game
{
class SceneAssets
{
public:
  [[nodiscard]] auto load() -> bool;
  [[nodiscard]] auto textures() const -> const engine::TextureStore& { return m_textures; }
  [[nodiscard]] auto models() const -> const std::vector<engine::ModelRef>& { return m_models; }
  [[nodiscard]] auto surfaces() const -> const std::vector<engine::Material>& { return m_surfaces; }

private:
  auto loadSurfaces() -> bool;
  engine::TextureStore m_textures;
  std::vector<engine::ModelRef> m_models;
  std::vector<engine::Material> m_surfaces;
};
}  // namespace game
