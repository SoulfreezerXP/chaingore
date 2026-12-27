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
  class Hud
  {
  public:
    auto load( engine::game::AssetManagerInterface& assetManager ) -> void;
    auto layout( glm::vec2 viewport, float stamina ) -> void;
    auto draw( engine::game::RenderSubmissionInterface& renderer ) const
        -> void;

  private:
    engine::game::Rectangle m_healthTrack;
    engine::game::Rectangle m_staminaTrack;
    engine::game::Rectangle m_healthFill;
    engine::game::Rectangle m_staminaFill;
    engine::game::Sprite m_vitals;
    engine::game::Sprite m_console;
    engine::game::Sprite m_chainsawIcon;
  };
}  // namespace chaingore
