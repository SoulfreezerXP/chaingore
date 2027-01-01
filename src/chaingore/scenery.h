#pragma once

#include <glm/ext/vector_float3.hpp>
#include <optional>
#include <vector>

#include "combat.h"
#include "engine/game/particle_emitter.h"
#include "trigger_context.h"

namespace engine::game
{
  class AssetManagerInterface;
  class Level;
}  // namespace engine::game

namespace chaingore
{
  struct CameraInput;
  class Trees;

  inline constexpr glm::vec3 farmhouse{ 141.8F, 0, 151 };
  inline constexpr glm::vec3 spawnPoint =
      farmhouse + glm::vec3{ .07F, 0, .24F };
  inline constexpr glm::vec3 sawPosition =
      farmhouse + glm::vec3{ -2.15F, 1.08F, -.16F };

  class Fire
  {
  public:
    Fire( engine::game::AssetManagerInterface& assets, glm::vec3 source,
          EntityId support, bool chimney );
    auto update( engine::game::Level& level, glm::vec3 observer, double dt )
        -> void;

  private:
    glm::vec3 m_source;
    EntityId m_support;
    engine::game::ParticleEmitter m_smoke;
    std::optional< engine::game::ParticleEmitter > m_flame;
  };

  // World-space fire sources are also used by the presentation layer.
  auto buildScenery( engine::game::Level& level,
                     engine::game::AssetManagerInterface& assets, Trees& trees,
                     EntityId player, TriggerContexts& contexts,
                     Feedback& feedback, const CameraInput& camera )
      -> std::vector< Fire >;
}  // namespace chaingore
