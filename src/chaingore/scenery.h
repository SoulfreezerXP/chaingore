#pragma once

#include <glm/ext/vector_float3.hpp>
#include <vector>

#include "combat.h"
#include "trigger_context_registry.h"
namespace engine::game
{
  class AssetManagerInterface;
}
namespace engine::game_ext
{
  class Level;
}

namespace chaingore
{
  struct CameraInput;

  inline constexpr glm::vec3 farmhouse{ 141.8F, 0, 151 };
  inline constexpr glm::vec3 spawnPoint =
      farmhouse + glm::vec3{ .07F, 0, .24F };
  inline constexpr glm::vec3 sawPosition =
      farmhouse + glm::vec3{ -2.15F, 1.08F, -.16F };

  struct Fire
  {
    glm::vec3 m_source;
    EntityId m_support;
    bool m_chimney{};
  };

  // World-space fire sources are also used by the presentation layer.
  auto buildScenery( engine::game_ext::Level& level,
                     engine::game::AssetManagerInterface& assets,
                     EntityId player, TriggerContextRegistry& contexts,
                     Feedback& feedback, const CameraInput& camera )
      -> std::vector< Fire >;
}  // namespace chaingore
