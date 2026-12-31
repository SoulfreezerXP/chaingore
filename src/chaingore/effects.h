#pragma once

#include <cstdint>
#include <deque>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <random>
#include <vector>

#include "combat.h"
#include "debris.h"
#include "engine/game/decal.h"
#include "engine/game/particle_batch.h"
#include "soul_flow.h"

namespace engine::game
{
  class AssetManagerInterface;
}

namespace chaingore
{
  class DemoLevel;
  class Effects
  {
  public:
    explicit Effects( engine::game::AssetManagerInterface& assets );
    auto update( const DemoLevel& game, float dt ) -> void;
    auto draw( engine::game::RenderSubmissionInterface& renderer ) const
        -> void;

    [[nodiscard]] auto souls() const -> const SoulFlow&
    {
      return m_souls;
    }

  private:
    using Instance = engine::game::ParticleBatch::Instance;
    using Texture = std::shared_ptr< const engine::game::Texture >;
    struct Particle
    {
      Instance m_start;
      glm::vec3 m_velocity;
      float m_gravity;
      float m_life;
      float m_age{};
    };
    auto random() -> float;
    auto burst( const Cue& cue ) -> void;
    auto fire( glm::vec3 position, bool chimney ) -> void;
    auto stain( glm::vec3 position, float diameter ) -> void;
    auto emit( Instance sprite, glm::vec3 velocity, float gravity, float life )
        -> void;

    Debris m_debris;
    SoulFlow m_souls;
    engine::game::ParticleBatch m_batch;
    std::minstd_rand m_random{
        static_cast< std::minstd_rand::result_type >( m_batch.id() ) };
    std::uint64_t m_serial{ 1 };
    float m_clock{}, m_time{};
    Texture m_drop, m_clot, m_pool, m_smear, m_flame, m_smoke, m_star, m_heart,
        m_glint;
    std::deque< engine::game::Decal > m_marks;
    std::vector< Particle > m_particles;
    std::vector< Instance > m_visible;
  };
}  // namespace chaingore
