#pragma once

#include <cstddef>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <memory>
#include <numbers>
#include <optional>

#include "engine/game/decal_emitter.h"
#include "engine/game/entity_state.h"
#include "engine/game/trigger_message.h"

namespace engine::game
{
  class Level;
  class Texture;
  struct Model;

  class ParticleEmitter
  {
  public:
    // The local launch velocity and its symmetric variation rotate with
    // the source. Acceleration is world space. A zero rate is burst-only.
    struct Settings
    {
      std::shared_ptr< const Texture > m_texture;
      glm::vec3 m_launch{};
      glm::vec3 m_spread{};
      glm::vec3 m_acceleration{};
      glm::vec2 m_startSize{ .1F };
      glm::vec2 m_endSize{ .1F };
      glm::vec4 m_startColor{ 1.F };
      glm::vec4 m_endColor{ 1.F, 1.F, 1.F, 0.F };
      float m_lifetime{ 1.F };
      float m_angleSpread{ std::numbers::pi_v< float > };
      float m_spin{};
      float m_rate{};
      bool m_inheritVisibility{};
      glm::vec3 m_positionSpread{};
      std::optional< DecalEmitter > m_onImpact{};
    };

    // Visual model particles use level gravity and bounce against surfaces.
    // They never enter the registry or send contact messages.
    struct ModelParticle
    {
      std::shared_ptr< const Model > m_model;
      TransformState m_transform;
      AppearanceState m_appearance;
      glm::vec3 m_velocity{}, m_spin{};
      float m_lifetime{ 1.F }, m_fade{};
      float m_restitution{}, m_tangentRetention{}, m_restSpeed{};
    };
    static auto emitModel( Level& level, ModelParticle particle ) -> void;

    explicit ParticleEmitter( Settings settings );
    [[nodiscard]] auto settings() const -> const Settings&
    {
      return *m_settings;
    }

    // One burst or a continuous source. The level owns emitted particles.
    auto emit( Level& level, const TransformState& source, std::size_t count,
               EntityId owner = {} ) const -> void;
    auto update( Level& level, const TransformState& source, double dt,
                 EntityId owner = {} ) -> void;

  private:
    std::shared_ptr< const Settings > m_settings;
    double m_remainder{};
  };
}  // namespace engine::game
