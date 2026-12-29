#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <glm/ext/vector_float2.hpp>
#include <memory>

#include "engine/game/sprite.h"

namespace engine::game
{
  class AssetManagerInterface;
  class RenderSubmissionInterface;
  class Texture;
}  // namespace engine::game

namespace chaingore
{
  class RollingCounter
  {
  public:
    using Digits =
        std::array< std::shared_ptr< const engine::game::Texture >, 10 >;
    auto load( engine::game::AssetManagerInterface& assets ) -> void;
    auto advance( std::uint32_t amount, float dt ) -> void;
    auto layout( glm::vec2 origin, glm::vec2 viewport, float scale,
                 const Digits& digits ) -> void;
    auto draw( engine::game::RenderSubmissionInterface& renderer ) const
        -> void;

  private:
    struct Wheel
    {
      engine::game::Sprite m_shell;
      engine::game::Sprite m_current;
      engine::game::Sprite m_next;
    };
    std::array< Wheel, 10 > m_wheels;
    std::size_t m_count{};
    std::uint32_t m_goal{};
    double m_from{};
    double m_value{};
    double m_duration{};
    double m_elapsed{};
  };
}  // namespace chaingore
