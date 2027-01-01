#pragma once

#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float4.hpp>

namespace engine::game
{
  class DrawInterface;

  // Screen coordinates are normalized to the viewport, origin at top left.
  class Rectangle
  {
  public:
    auto setPosition( glm::vec2 value ) -> void
    {
      m_position = value;
    }
    auto setDimensions( glm::vec2 value ) -> void
    {
      m_dimensions = value;
    }
    auto setRotation( float angle ) -> void
    {
      m_rotation = angle;
    }
    auto setColor( glm::vec4 value ) -> void
    {
      m_color = value;
    }
    auto setOpacity( float value ) -> void
    {
      m_opacity = value;
    }
    auto setVisible( bool value ) -> void
    {
      m_visible = value;
    }

    [[nodiscard]] auto position() const -> glm::vec2
    {
      return m_position;
    }
    [[nodiscard]] auto dimensions() const -> glm::vec2
    {
      return m_dimensions;
    }
    [[nodiscard]] auto rotation() const -> float
    {
      return m_rotation;
    }
    [[nodiscard]] auto color() const -> glm::vec4
    {
      return m_color;
    }
    [[nodiscard]] auto opacity() const -> float
    {
      return m_opacity;
    }
    [[nodiscard]] auto isVisible() const -> bool
    {
      return m_visible;
    }

    virtual ~Rectangle() = default;
    virtual auto draw( DrawInterface& renderer ) const -> void;

  private:
    glm::vec2 m_position{};
    glm::vec2 m_dimensions{};
    glm::vec4 m_color{ 1.F };
    float m_rotation{};
    float m_opacity{ 1.F };
    bool m_visible{ true };
  };
}  // namespace engine::game
