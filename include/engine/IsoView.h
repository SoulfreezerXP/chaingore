#pragma once

#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace engine
{
// Orthonormal axes shared with the orthographic renderer. The camera target
// moves, while the orientation and the size of the viewport stay fixed.
class IsoView
{
public:
  explicit IsoView( glm::vec3 target = {} )
      : m_center( target ),
        m_right( glm::normalize( glm::vec3{ 1, 1, 0 } ) ),
        m_up( glm::normalize( glm::cross( eyeOffset, m_right ) ) )
  {
  }
  [[nodiscard]] auto center() const -> glm::vec3
  {
    return m_center;
  }
  static constexpr glm::vec3 eyeOffset{ 12, -12, 16 };
  static constexpr glm::vec3 sun{ -.6F, -.4F, 1 };
  static constexpr glm::vec2 half{ 10.8F, 8.1F };
  [[nodiscard]] auto project( glm::vec3 point ) const -> glm::vec2
  {
    const auto delta = point - m_center;
    return { glm::dot( delta, m_right ), glm::dot( delta, m_up ) };
  }

  [[nodiscard]] auto overlaps( glm::vec3 point, glm::vec3 extent,
                               float margin = 0 ) const -> bool
  {
    const auto offset = glm::abs( project( point ) );
    return offset.x <=
               half.x + margin + glm::dot( glm::abs( m_right ), extent ) &&
           offset.y <= half.y + margin + glm::dot( glm::abs( m_up ), extent );
  }

  [[nodiscard]] auto reaches( glm::vec3 point, float radius ) const -> bool
  {
    const auto distance =
        glm::max( glm::abs( project( point ) ) - half, glm::vec2{ 0 } );
    return glm::dot( distance, distance ) <= radius * radius;
  }

  // Include all world points under the screen between the floor and the
  // highest scene detail. The broad phase also covers the shadow extrusion.
  [[nodiscard]] auto queryHalf( float margin = 0 ) const -> glm::vec3
  {
    constexpr float height = 12;
    const auto diagonal =
        ( half.y + margin + height * m_up.z ) / ( m_up.y - m_up.x );
    const auto span = ( half.x + margin ) * m_right.x + diagonal;
    return { span, span, height };
  }

  [[nodiscard]] auto castsIntoView( glm::vec3 point, glm::vec3 extent ) const
      -> bool
  {
    const auto shift = -sun * ( std::max( 0.0F, point.z + extent.z ) * .5F );
    return overlaps( point + shift, extent + glm::abs( shift ) );
  }

private:
  glm::vec3 m_center;
  glm::vec3 m_right;
  glm::vec3 m_up;
};
}  // namespace engine
