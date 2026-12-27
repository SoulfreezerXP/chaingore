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
  class LoadingScreen
  {
  public:
    explicit LoadingScreen( engine::game::AssetManagerInterface& assetManager );
    auto update( glm::vec2 viewport, float progress, double deltaTime ) -> void;
    [[nodiscard]] auto isProgressComplete() const -> bool;
    [[nodiscard]] auto isFinished() const -> bool;
    auto draw( engine::game::RenderSubmissionInterface& renderer ) const
        -> void;

  private:
    engine::game::Rectangle m_backdrop;
    engine::game::Sprite m_title;
    engine::game::Rectangle m_track;
    engine::game::Rectangle m_fill;
    engine::game::Rectangle m_tip;
    engine::game::Sprite m_frame;
    float m_progress{};
    float m_secondsAtFullProgress{};
  };
}  // namespace chaingore
