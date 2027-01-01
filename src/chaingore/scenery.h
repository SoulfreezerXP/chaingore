#pragma once

#include <glm/ext/vector_float3.hpp>
#include <optional>

#include "engine/game/particle_emitter.h"
#include "trigger_context.h"

namespace engine::game
{
  class AssetManagerInterface;
  class Level;
}  // namespace engine::game

namespace chaingore
{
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
}  // namespace chaingore
