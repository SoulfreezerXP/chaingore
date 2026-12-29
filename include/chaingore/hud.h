#pragma once

#include <array>
#include <cstdint>
#include <glm/ext/vector_float2.hpp>
#include <optional>

#include "chaingore/rolling_counter.h"
#include "engine/game/camera.h"
#include "engine/game/filled_area.h"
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
  class Player;

  class Hud
  {
  public:
    auto load( engine::game::AssetManagerInterface& assetManager ) -> void;
    auto updateDamage( const Player& player ) -> void;
    auto drawDamage( engine::game::RenderSubmissionInterface& renderer ) const
        -> void;
    auto updateGore( std::uint32_t amount, bool recovered, float dt ) -> void;
    auto updateVictory( bool bossDefeated, float dt ) -> void;
    auto updateTanks( double deltaTime, const Player& player,
                      const engine::game::Camera& camera ) -> void;
    struct Status
    {
      bool m_pickup{};
      bool m_recover{};
      bool m_gamepad{};
      std::optional< glm::vec2 > m_focus;
      std::optional< float > m_boss;
    };
    auto layout( glm::vec2 viewport, const Player& player, Status status )
        -> void;
    [[nodiscard]] auto toggleInventory() -> bool;
    [[nodiscard]] auto inventoryOpen() const -> bool
    {
      return m_inventoryOpen;
    }
    [[nodiscard]] auto mapOpen() const -> bool
    {
      return m_fullMap;
    }
    auto toggleMap() -> void;
    auto drawOverview( engine::game::RenderSubmissionInterface& renderer,
                       const engine::game::World& world ) const -> bool;
    auto draw( engine::game::RenderSubmissionInterface& renderer,
               const engine::game::World& world ) const -> void;

  private:
    struct Tank
    {
      engine::game::FilledArea m_liquid;
      engine::game::FilledArea m_rim;
      float m_level{};
      float m_tilt{};
      float m_speed{};
      float m_phase{};
    };
    using Counter = std::array< engine::game::Sprite, 3 >;
    RollingCounter::Digits m_digits;
    Counter m_healthNumber;
    Counter m_staminaNumber;
    engine::game::Sprite m_leftHand;
    engine::game::Sprite m_rightHand;
    engine::game::Sprite m_pickup;
    engine::game::Sprite m_padPickup;
    engine::game::Sprite m_recoverKey;
    engine::game::Sprite m_recoverPad;
    engine::game::Sprite m_padClose;
    engine::game::Sprite m_target;
    engine::game::Sprite m_boss;
    engine::game::Rectangle m_bossTrack;
    engine::game::Rectangle m_bossFill;
    engine::game::Rectangle m_wound;
    Tank m_fuel;
    Tank m_oil;
    glm::vec2 m_previousVelocity{};
    engine::game::Camera m_mapCamera;
    engine::game::Sprite m_mapFrame;
    engine::game::Sprite m_mapArrow;
    bool m_fullMap{};
    bool m_inventoryOpen{};
    engine::game::Sprite m_inventory;
    engine::game::Sprite m_gore;
    engine::game::Sprite m_pulse;
    engine::game::Sprite m_recovered;
    engine::game::Sprite m_victory;
    RollingCounter m_goreNumber;
    float m_countTime{};
    float m_bannerTime{};
    float m_victoryTime{};
    engine::game::Rectangle m_healthTrack;
    engine::game::Rectangle m_staminaTrack;
    engine::game::Rectangle m_healthFill;
    engine::game::Rectangle m_staminaFill;
    engine::game::Sprite m_vitals;
    engine::game::Sprite m_console;
    engine::game::Sprite m_chainsawIcon;
  };
}  // namespace chaingore
