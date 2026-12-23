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
    glm::vec2 m_uv{ 0.0F };
    glm::vec4 m_color{ 1.0F };

    std::array< std::uint32_t, 4 > m_joints{};
    std::array< float, 4 > m_weights{};
  };

  struct Mesh
  {
    // Centered box with full extents in metres.
    [[nodiscard]] static auto createBox( glm::vec3 dimensions ) -> Mesh;

    std::vector< Vertex > m_vertices;
    std::vector< std::uint32_t > m_indices;
  };
}  // namespace engine::game
