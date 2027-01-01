#pragma once

#include <array>
#include <cstdint>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/vector_float3.hpp>
#include <optional>
#include <string>

namespace engine::game
{
  // One shape in the collision mesh template, relative to a bone or model
  // origin.
  struct CollisionShapeTemplate
  {
    std::string m_name;
    std::int32_t m_boneIndex{ -1 };
    glm::vec3 m_center{};
    glm::vec3 m_size{};
    glm::quat m_rotation{ 1.F, 0.F, 0.F, 0.F };
  };

  // A shape in the coordinate frame of a query or debug view.
  struct OrientedBox
  {
    glm::vec3 m_center;
    glm::vec3 m_halfExtent;
    std::array< glm::vec3, 3 > m_axes;
  };

  struct SegmentHit
  {
    // A negative entry means the segment starts inside the box.
    float m_fraction;
    glm::vec3 m_normal;
    glm::vec3 m_up;
  };

  [[nodiscard]] auto intersectSegment( const OrientedBox& box, glm::vec3 from,
                                       glm::vec3 to )
      -> std::optional< SegmentHit >;
}  // namespace engine::game
