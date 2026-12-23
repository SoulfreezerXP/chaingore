#pragma once

#include <cstdint>
#include <glm/ext/vector_float3.hpp>
#include <memory>

#include "engine/game/box.h"
#include "engine/game/entity.h"

namespace engine::game
{
  class RenderSubmissionInterface;

  enum class LightType : std::uint8_t
  {
    Ambient,
    Point,
    Spot,
    Directional
  };

  class Light : public Entity
  {
  public:
    [[nodiscard]] auto type() const -> LightType;
    auto setType( LightType type ) -> void;

    [[nodiscard]] auto intensity() const -> float;
    auto setIntensity( float intensity ) -> void;

    // Full cone angle in radians, used by spot lights.
    [[nodiscard]] auto openingAngle() const -> float;
    auto setOpeningAngle( float angle ) -> void;

    [[nodiscard]] auto considersLightBlocking() const -> bool;
    auto setConsidersLightBlocking( bool enabled ) -> void;

    [[nodiscard]] auto color() const -> glm::vec3;
    auto setColor( glm::vec3 color ) -> void;

    [[nodiscard]] auto radius() const -> float;
    auto setRadius( float radius ) -> void;

    [[nodiscard]] auto oldState() const -> const Light* override;
    auto saveOldState() -> void override;
    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  private:
    auto updateDebugBox() -> void;

    std::unique_ptr< Light > m_oldState;
    Box m_debugBox;
    // Ambient and directional lights ignore position and radius.
    LightType m_type{ LightType::Point };
    float m_intensity{ 1.0F };
    float m_openingAngle{ 0.785398163F };
    bool m_considersLightBlocking{ true };
    glm::vec3 m_color{ 1.0F };
    float m_radius{};
  };
}  // namespace engine::game
