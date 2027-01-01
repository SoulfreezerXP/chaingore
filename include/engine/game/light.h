#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>

#include "engine/game/entity.h"
#include "engine/game/entity_state.h"

namespace engine::game
{
  enum class LightType : std::uint8_t
  {
    Ambient,
    Point,
    Spot,
    Directional
  };

  struct LightSettings
  {
    LightType m_type{ LightType::Point };
    glm::vec3 m_color{ 1.F };
    float m_intensity{ 1.F };
    float m_radius{};                     // Metres for point and spot lights.
    float m_openingAngle{ .785398163F };  // Full spot cone in radians.
    bool m_considersLightBlocking{ true };
  };

  class Light : public Entity
  {
  public:
    explicit Light( LightSettings settings, TransformState transform = {},
                    UpdatePolicy policy = UpdatePolicy::Near );

  protected:
    auto draw( DrawInterface& renderer, const RenderStates& states ) const
        -> void override;

  private:
    friend class LevelRegistry;
    const LightSettings m_settings;
  };
}  // namespace engine::game
