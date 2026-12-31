#pragma once

#include <array>
#include <cstdint>
#include <glm/common.hpp>
#include <glm/ext/quaternion_common.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/ext/vector_float3.hpp>
#include <string>

namespace engine::game
{
  // Local to the parent. Shared by clip blending and frame interpolation.
  struct BonePose
  {
    glm::vec3 m_translation;
    glm::quat m_rotation;
    glm::vec3 m_scale;

    friend auto operator==( const BonePose&, const BonePose& )
        -> bool = default;
  };

  inline auto interpolate( const BonePose& from, const BonePose& to, float t )
      -> BonePose
  {
    return { .m_translation = glm::mix( from.m_translation, to.m_translation, t ),
             .m_rotation = glm::slerp( from.m_rotation, to.m_rotation, t ),
             .m_scale = glm::mix( from.m_scale, to.m_scale, t ) };
  }

  struct Bone
  {
    std::string m_name;
    std::int32_t m_parentIndex{ -1 };

    std::array< float, 3 > m_translation{};
    std::array< float, 4 > m_rotation{ 0.0F, 0.0F, 0.0F, 1.0F };
    std::array< float, 3 > m_scale{ 1.0F, 1.0F, 1.0F };
    
    // Column-major inverse bind matrix.
    std::array< float, 16 > m_inverseBind{ 1, 0, 0, 0, 0, 1, 0, 0,
                                           0, 0, 1, 0, 0, 0, 0, 1 };
  };
}  // namespace engine::game
