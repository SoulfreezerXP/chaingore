#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <vector>

#include "chaingore/gore_balance.h"
#include "engine/game/particle_batch.h"

namespace engine::game
{
  class AssetManagerInterface;
  class RenderSubmissionInterface;
  class Texture;
}  // namespace engine::game

namespace chaingore
{
  // Visual transfer only. Gameplay already owns the reward.
  class GoreFlow
  {
  public:
    auto load( engine::game::AssetManagerInterface& assets ) -> void;
    struct Arrival
    {
      std::uint32_t m_amount{};
      bool m_recovered{};
    };
    [[nodiscard]] auto update( const GoreBalance& balance, glm::vec3 chest,
                               float dt ) -> Arrival;
    auto draw( engine::game::RenderSubmissionInterface& renderer ) const
        -> void;

  private:
    struct Stream
    {
      GoreGain m_gain;
      std::uint64_t m_serial;
      float m_age{};
    };
    auto trace( const Stream& stream, glm::vec3 chest ) -> void;
    std::shared_ptr< const engine::game::Texture > m_wisp;
    std::vector< Stream > m_streams;
    std::uint64_t m_next{};
    std::vector< engine::game::ParticleBatch::Instance > m_particles;
    engine::game::ParticleBatch m_batch;
  };
}  // namespace chaingore
