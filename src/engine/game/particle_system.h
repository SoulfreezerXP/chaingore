#pragma once

#include <cstddef>
#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>
#include <random>
#include <vector>

#include "engine/game/entity_state.h"
#include "engine/game/particle_batch.h"
#include "engine/game/particle_emitter.h"
#include "engine/game/trigger_message.h"

namespace engine::game
{
  class Level;
  class DrawInterface;

  class ParticleSystem
  {
  public:
    static constexpr std::size_t capacity = 4096;
    auto emit(
        const std::shared_ptr< const ParticleEmitter::Settings >& settings,
        const TransformState& source, std::size_t count, EntityId owner )
        -> void;
    auto emitModel( ParticleEmitter::ModelParticle particle ) -> void;
    auto update( Level& level, double deltaTime ) -> void;
    auto draw( const Level& level, DrawInterface& renderer ) const -> void;

  private:
    struct Particle
    {
      std::shared_ptr< const ParticleEmitter::Settings > m_settings;
      EntityId m_owner;
      std::uint64_t m_serial;
      glm::vec3 m_position;
      glm::vec3 m_velocity;
      float m_lifetime;
      float m_scale;
      float m_angle;
      float m_spin;
      float m_age{};
    };
    struct ModelInstance
    {
      ParticleEmitter::ModelParticle m_particle;
      TransformState m_previous;
      AppearanceState m_previousAppearance;
      float m_opacity;
      float m_radius;
      bool m_resting{};
    };
    std::vector< ModelInstance > m_models;
    mutable ParticleBatch m_batch;
    std::uint64_t m_serial{};
    std::minstd_rand m_random{
        static_cast< std::minstd_rand::result_type >( m_batch.id() ) };
    std::vector< Particle > m_particles;
    mutable std::vector< ParticleBatch::Instance > m_instances;
  };
}  // namespace engine::game
