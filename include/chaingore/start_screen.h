#pragma once

#include <glm/ext/vector_float2.hpp>

#include "engine/game/rectangle.h"
#include "engine/game/sprite.h"

namespace engine::game
{
  class AssetManagerInterface;
  struct Event;
  class RenderSubmissionInterface;
}  // namespace engine::game

namespace chaingore
{
  class StartScreen
  {
  public:
    explicit StartScreen( engine::game::AssetManagerInterface& assetManager );
    auto layout( glm::vec2 viewport ) -> void;
    [[nodiscard]] auto handleInput( const engine::game::Event& event ) -> bool;
    auto draw( engine::game::RenderSubmissionInterface& renderer ) const
        -> void;

  private:
    engine::game::Rectangle m_backdrop;
    engine::game::Sprite m_title;
    engine::game::Sprite m_startButton;
    engine::game::Sprite m_settingsButton;
    glm::vec2 m_viewport{};
  };
}  // namespace chaingore
