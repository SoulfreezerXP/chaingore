#pragma once

#include <glm/ext/vector_float3.hpp>
#include <memory>

namespace engine::game
{
  class AssetManagerInterface;
  class DecalEmitter;
  class Level;
  struct Model;
  class ParticleEmitter;
}  // namespace engine::game

namespace chaingore
{
  class Debris;

  // Copyable effect recipe. The level owns the sources. A burst captures
  // its transform at emission, so simultaneous hits can share the sources.
  class Gore
  {
  public:
    Gore( engine::game::Level& level,
          engine::game::AssetManagerInterface& assets );
    auto burst( glm::vec3 point, glm::vec3 forward, glm::vec3 bladeTravel,
                Debris& debris ) const -> void;
    auto cut( glm::vec3 point, glm::vec3 towardAttacker, int damage ) const
        -> void;
    auto wound( glm::vec3 point, glm::vec3 forward ) const -> void;
    auto bleed( glm::vec3 point ) const -> void;

  private:
    std::shared_ptr< const engine::game::Model > m_canvas, m_tissue, m_bone,
        m_offal;
    engine::game::ParticleEmitter& m_blood;
    engine::game::ParticleEmitter& m_clots;
    engine::game::ParticleEmitter& m_mist;
    engine::game::DecalEmitter& m_pool;
  };
}  // namespace chaingore
