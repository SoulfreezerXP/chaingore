#pragma once
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <vector>

#include "combat.h"
#include "engine/game/particle_batch.h"
#include "engine/game/texture.h"

namespace engine::game
{
  class AssetManagerInterface;
}

namespace chaingore
{
  // The player has already received the reward. Only its display is delayed.
  class SoulFlow
  {
  public:
    explicit SoulFlow( engine::game::AssetManagerInterface& assets );
    auto update( const Feedback& feedback, glm::vec3 chest, float dt ) -> void;
    auto draw( engine::game::RenderSubmissionInterface& renderer ) const
        -> void;
    [[nodiscard]] auto displayed() const -> unsigned;
    [[nodiscard]] auto recovered() const -> bool
    {
      return m_recovered;
    }
    [[nodiscard]] auto flash() const -> float;

  private:
    struct Trail
    {
      Cue m_gain;
      std::uint64_t m_base;
      float m_age{};
    };
    auto trace( const Trail& trail, glm::vec3 chest ) -> void;
    std::shared_ptr< const engine::game::Texture > m_wisp;
    engine::game::ParticleBatch m_batch;
    std::vector< engine::game::ParticleBatch::Instance > m_points;
    std::vector< Trail > m_flights;
    std::uint64_t m_next{};
    bool m_recovered{};
    unsigned m_goal{};
    double m_reading{}, m_from{};
    float m_elapsed{ 1.F }, m_duration{ 1.F };
  };
}  // namespace chaingore
