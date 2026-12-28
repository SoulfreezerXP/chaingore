#pragma once

#include <cstddef>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <random>
#include <vector>

#include "engine/game/particle_batch.h"

namespace engine::game
{
  class Level;
  class ParticleEmitter;
  class RenderSubmissionInterface;

  class ParticleSystem
  {
  public:
    static constexpr std::size_t capacity = 4096;
    auto emit( const ParticleEmitter& source, std::size_t count ) -> void;
    auto update( const Level& level, double deltaTime ) -> void;
    auto draw( RenderSubmissionInterface& renderer ) const -> void;

  private:
    struct Particle
    {
      const ParticleEmitter* m_source;
      std::uint64_t m_serial;
      glm::vec3 m_position;
      glm::vec3 m_velocity;
      float m_lifetime;
      float m_scale;
      float m_angle;
      float m_spin;
      float m_age{};
    };
    mutable ParticleBatch m_batch;
    std::uint64_t m_serial{};
    std::minstd_rand m_random{
        static_cast< std::minstd_rand::result_type >( m_batch.id() ) };
    std::vector< Particle > m_particles;
    mutable std::vector< ParticleBatch::Instance > m_instances;
  };
}  // namespace engine::game
