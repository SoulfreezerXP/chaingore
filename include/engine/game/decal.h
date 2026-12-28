#pragma once

#include <glm/ext/matrix_float3x3.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <memory>
#include <vector>

#include "engine/game/asset_id.h"
#include "engine/game/entity.h"

namespace engine::game
{
  class RenderSubmissionInterface;
  class Texture;
  struct SurfaceHit;

  // XY is the image plane, +Z is the outward normal. A zero lifetime
  // denotes a persistent, explicitly placed mark.
  class Decal : public Entity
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

    explicit Decal( Style style );
    static auto validate( const Style& style ) -> void;
    [[nodiscard]] auto color() const -> glm::vec4;
    [[nodiscard]] auto textureId() const -> AssetId;
    [[nodiscard]] auto expired() const -> bool;
    // Anchor to the receiver, never to a replaceable piece of geometry.
    auto project( const SurfaceHit& hit ) -> void;
    [[nodiscard]] auto receiver() const -> const Entity*;
    // Local XY rectangles in metres, relative to the uncropped image.
    auto appendClips( std::vector< glm::vec4 >& clips ) const -> void;

    auto update( double deltaTime ) -> void override;
    auto draw( RenderSubmissionInterface& renderer ) const -> void override;

  private:
    Style m_style;
    auto followSurface() -> void;
    const Entity* m_receiver{};
    glm::vec3 m_localPoint{};
    glm::mat3 m_localFrame{ 1.F };
    bool m_rotateWithEntity{};
    float m_age{};
  };
}  // namespace engine::game
