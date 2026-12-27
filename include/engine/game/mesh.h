#pragma once

#include <array>
#include <cstdint>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>
#include <vector>

namespace engine::game
{
  struct Vertex
  {
    glm::vec3 m_position{ 0.0F };
    glm::vec3 m_normal{ 0.0F };
    glm::vec2 m_surfaceUv{ 0.0F };
    glm::vec4 m_color{ 1.0F };

    std::array< std::uint32_t, 4 > m_joints{};
    std::array< float, 4 > m_weights{};

    glm::vec2 m_maskUv{ 0.0F };
  };

  // Normalized bounds of a piece in the original box's local XYZ axes.
  // Both UV sets use the same region, including on mirrored faces.
  struct BoxUvRegion
  {
    glm::vec3 m_min{ 0.0F };
    glm::vec3 m_max{ 1.0F };
  };

  struct Mesh
  {
    // Dimensions describe the centered piece in metres. UV extents describe
    // the entire original box along X, Y and Z before cropping to the region.
    [[nodiscard]] static auto createBox(
        glm::vec3 dimensions,
        glm::vec3 surfaceUvExtents = glm::vec3{ 1.0F },
        glm::vec3 maskUvExtents = glm::vec3{ 1.0F },
        BoxUvRegion region = {} ) -> Mesh;

    std::vector< Vertex > m_vertices;
    std::vector< std::uint32_t > m_indices;
  };
}  // namespace engine::game
