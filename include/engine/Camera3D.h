#pragma once

#include <algorithm>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace engine
{
// Orthographic 3D camera. Orientation is arbitrary; the initial pose is
// the game's existing isometric-style view, not an engine restriction.
class Camera3D
{
public:
  auto setTarget( glm::vec3 target ) -> void { m_target = target; }
  auto setOffset( glm::vec3 offset ) -> void { m_offset = offset; }
  auto setUp( glm::vec3 up ) -> void { m_up = up; }
  auto setHalfHeight( float halfHeight ) -> void { m_halfHeight = halfHeight; }
  auto setClipPlanes( float nearPlane, float farPlane ) -> void
  {
    m_nearPlane = nearPlane;
    m_farPlane = farPlane;
  }

  [[nodiscard]] auto target() const -> glm::vec3 { return m_target; }
  [[nodiscard]] auto offset() const -> glm::vec3 { return m_offset; }
  [[nodiscard]] auto up() const -> glm::vec3 { return m_up; }
  [[nodiscard]] auto halfHeight() const -> float { return m_halfHeight; }
  [[nodiscard]] auto nearPlane() const -> float { return m_nearPlane; }
  [[nodiscard]] auto farPlane() const -> float { return m_farPlane; }
  [[nodiscard]] auto eye() const -> glm::vec3 { return m_target + m_offset; }
  [[nodiscard]] auto forward() const -> glm::vec3 { return -glm::normalize( m_offset ); }
  [[nodiscard]] auto right() const -> glm::vec3
  {
    return glm::normalize( glm::cross( forward(), m_up ) );
  }
  [[nodiscard]] auto vertical() const -> glm::vec3
  {
    return glm::normalize( glm::cross( right(), forward() ) );
  }

private:
  glm::vec3 m_target{};
  glm::vec3 m_offset{ 12, -12, 16 };
  glm::vec3 m_up{ 0, 0, 1 };
  float m_halfHeight{ 8.1F };
  float m_nearPlane{ .1F };
  float m_farPlane{ 65.F };
};

// Camera-dependent queries are deliberately outside the spatial registry.
// All axes and clip distances are taken from the same camera as the renderer.
class CameraView
{
public:
  explicit CameraView( const Camera3D& camera = {}, float aspect = 4.F / 3.F )
      : m_center( camera.target() ), m_half( camera.halfHeight() * aspect, camera.halfHeight() ),
        m_right( camera.right() ), m_up( camera.vertical() ), m_forward( camera.forward() ),
        m_near( camera.nearPlane() - glm::length( camera.offset() ) ),
        m_far( camera.farPlane() - glm::length( camera.offset() ) )
  {
  }

  [[nodiscard]] auto center() const -> glm::vec3 { return m_center; }
  [[nodiscard]] auto halfExtent() const -> glm::vec2 { return m_half; }
  static constexpr glm::vec3 sun{ -.6F, -.4F, 1 };

  [[nodiscard]] auto project( glm::vec3 point ) const -> glm::vec2
  {
    const auto delta = point - m_center;
    return { glm::dot( delta, m_right ), glm::dot( delta, m_up ) };
  }

  [[nodiscard]] auto overlaps( glm::vec3 point, glm::vec3 extent, float margin = 0 ) const -> bool
  {
    const auto offset = glm::abs( project( point ) );
    const auto depth = glm::dot( point - m_center, m_forward );
    const auto depthRadius = glm::dot( glm::abs( m_forward ), extent );
    return offset.x <= m_half.x + margin + glm::dot( glm::abs( m_right ), extent ) &&
           offset.y <= m_half.y + margin + glm::dot( glm::abs( m_up ), extent ) &&
           depth + depthRadius >= m_near - margin && depth - depthRadius <= m_far + margin;
  }

  [[nodiscard]] auto reaches( glm::vec3 point, float radius ) const -> bool
  {
    const auto distance = glm::max( glm::abs( project( point ) ) - m_half, glm::vec2{ 0 } );
    const auto depth = glm::dot( point - m_center, m_forward );
    const auto depthDistance = std::max( { 0.F, m_near - depth, depth - m_far } );
    return glm::dot( distance, distance ) + depthDistance * depthDistance <= radius * radius;
  }

  // Conservative AABB of the complete orthographic frustum. No fixed
  // world-height assumption or division by an isometric axis component.
  [[nodiscard]] auto queryHalf( float margin = 0 ) const -> glm::vec3
  {
    return glm::abs( m_right ) * ( m_half.x + margin ) +
           glm::abs( m_up ) * ( m_half.y + margin ) +
           glm::abs( m_forward ) * ( std::max( -m_near, m_far ) + margin );
  }

  [[nodiscard]] auto castsIntoView( glm::vec3 point, glm::vec3 extent ) const -> bool
  {
    const auto shift = -sun * ( std::max( 0.F, point.z + extent.z ) * .5F );
    return overlaps( point + shift, extent + glm::abs( shift ) );
  }

private:
  glm::vec3 m_center;
  glm::vec2 m_half;
  glm::vec3 m_right;
  glm::vec3 m_up;
  glm::vec3 m_forward;
  float m_near;
  float m_far;
};
}  // namespace engine
