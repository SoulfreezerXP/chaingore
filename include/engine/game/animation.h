#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::game
{
  enum class AnimationPath : std::uint8_t
  {
    Translation,
    Rotation,
    Scale
  };

  enum class AnimationInterpolation : std::uint8_t
  {
    Linear,
    Step,
    CubicSpline
  };

  struct AnimationTrack
  {
    std::uint32_t m_boneIndex{};
    AnimationPath m_path{};
    AnimationInterpolation m_interpolation{};

    std::vector< float > m_times;

    // XYZ for translation/scale, XYZW for rotation. Cubic: in/value/out.
    std::vector< std::array< float, 4 > > m_values;
  };

  struct Animation
  {
    std::string m_name;
    std::vector< AnimationTrack > m_tracks;
    float m_duration{};
  };
}  // namespace engine::game
