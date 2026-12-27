#pragma once

#include <glm/ext/vector_float2.hpp>

#include "engine/game/camera.h"
#include "engine/game/rectangle.h"
#include "engine/game/sprite.h"

namespace engine::game
{
  class World;
  class Entity;
  class AssetManagerInterface;
  class RenderSubmissionInterface;
}  // namespace engine::game

namespace chaingore
{
  class Hud
  {
  public:
    auto load( engine::game::AssetManagerInterface& assetManager ) -> void;
    auto layout( glm::vec2 viewport, float stamina,
                 const engine::game::Entity& player ) -> void;
    auto toggleMap() -> void;
    auto drawOverview( engine::game::RenderSubmissionInterface& renderer,
                       const engine::game::World& world ) const -> bool;
    auto draw( engine::game::RenderSubmissionInterface& renderer,
               const engine::game::World& world ) const -> void;

  private:
    engine::game::Camera m_mapCamera;
    engine::game::Sprite m_mapFrame;
    engine::game::Sprite m_mapArrow;
    bool m_fullMap{};
    engine::game::Rectangle m_healthTrack;
    engine::game::Rectangle m_staminaTrack;
    engine::game::Rectangle m_healthFill;
    engine::game::Rectangle m_staminaFill;
    engine::game::Sprite m_vitals;
    engine::game::Sprite m_console;
    engine::game::Sprite m_chainsawIcon;
  };
}  // namespace chaingore
