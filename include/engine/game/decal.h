#pragma once

#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <memory>
#include <span>
#include <vector>

#include "engine/game/asset_id.h"
#include "engine/game/entity_state.h"
#include "engine/game/trigger_message.h"

namespace engine::game
{
  class DrawInterface;
  class Level;
  class Texture;
  struct SurfaceHit;

  // XY lies on the receiving face. The anchor stays on its owner even
  // when cutting a surface replaces the original collision shape.
  class Decal
  {
  public:
    struct Style
    {
      std::shared_ptr< const Texture > m_texture;
      glm::vec2 m_size{ 1.F };
      glm::vec4 m_color{ 1.F };
      float m_lifetime{};
      float m_fade{};
    };

    Decal( const Level& level, const SurfaceHit& hit, Style style );
    static auto validate( const Style& style ) -> void;
    auto update( const Level& level, float dt ) -> void;
    auto draw( DrawInterface& renderer ) const -> void;

    [[nodiscard]] auto expired() const -> bool;
    [[nodiscard]] auto textureId() const -> AssetId;
    [[nodiscard]] auto color() const -> glm::vec4;
    [[nodiscard]] auto dimensions() const -> glm::vec2
    {
      return m_style.m_size;
    }
    [[nodiscard]] auto previous() const -> const TransformState&
    {
      return m_previous;
    }
    [[nodiscard]] auto current() const -> const TransformState&
    {
      return m_current;
    }
    [[nodiscard]] auto clips() const -> std::span< const glm::vec4 >
    {
      return m_clips;
    }

  private:
    Style m_style;
    EntityId m_receiver;
    bool m_rotateWithEntity;
    glm::vec3 m_localPoint;
    glm::quat m_localRotation;
    TransformState m_previous, m_current;
    std::vector< glm::vec4 > m_clips;
    float m_opacity{ 1.F };
    float m_age{};
  };
}  // namespace engine::game
