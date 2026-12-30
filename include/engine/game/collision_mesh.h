#pragma once

#include <array>
#include <cstdint>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/vector_float3.hpp>
#include <string>
#include <string_view>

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
    std::string_view m_name{};  // Borrowed from the source shape when supplied.
  };

  // Shape names and an approximate world-space point for the first contact.
  struct MeshContact
  {
    std::string_view m_source;
    std::string_view m_target;
    glm::vec3 m_point;
  };
}  // namespace engine::game
