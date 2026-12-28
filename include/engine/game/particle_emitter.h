#pragma once

#include <cstddef>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <memory>
#include <numbers>

#include "engine/game/entity.h"

namespace engine::game
{
  class DecalEmitter;
  class RenderSubmissionInterface;
  class Texture;

  class ParticleEmitter : public Entity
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
      // Optional, level-owned destination for the first surface contact.
      const DecalEmitter* m_onImpact{};
    };

    explicit ParticleEmitter( Settings settings );
    [[nodiscard]] auto settings() const -> const Settings&;
    auto emit( std::size_t count ) const -> void;
    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  private:
    Settings m_settings;
    double m_remainder{};
  };
}  // namespace engine::game
