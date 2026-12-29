#pragma once

#include <glm/ext/vector_float2.hpp>

#include "engine/game/rectangle.h"
#include "engine/game/sprite.h"

namespace engine::game
{
  class AssetManagerInterface;
  class RenderSubmissionInterface;
}  // namespace engine::game

namespace chaingore
{
  class DefeatScreen
  {
  public:
    explicit DefeatScreen( engine::game::AssetManagerInterface& assets );
    auto update( glm::vec2 viewport, float dt ) -> void;
    [[nodiscard]] auto ready() const -> bool
    {
      return m_elapsed >= 1.65F;
    }
    auto draw( engine::game::RenderSubmissionInterface& renderer ) const
        -> void;

  private:
    engine::game::Rectangle m_veil;
    engine::game::Sprite m_title;
    engine::game::Sprite m_retry;
    float m_elapsed{};
  };
}  // namespace chaingore
