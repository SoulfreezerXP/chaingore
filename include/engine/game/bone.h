#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace engine::game
{
  struct Bone
  {
    std::string m_name;
    std::int32_t m_parent{ -1 };

    std::array< float, 3 > m_translation{};
    std::array< float, 4 > m_rotation{ 0.0F, 0.0F, 0.0F, 1.0F };
    std::array< float, 3 > m_scale{ 1.0F, 1.0F, 1.0F };
    
    // Column-major inverse bind matrix.
    std::array< float, 16 > m_inverseBind{ 1, 0, 0, 0, 0, 1, 0, 0,
                                           0, 0, 1, 0, 0, 0, 0, 1 };
  };
}  // namespace engine::game
