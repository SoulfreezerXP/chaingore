#pragma once
#include <array>
#include <cstdint>
#include <glm/ext/vector_float2.hpp>
#include <memory>
#include <string>

#include "engine/game/camera.h"
#include "engine/game/filled_area.h"
#include "engine/game/rectangle.h"
#include "engine/game/sprite.h"
#include "engine/game/text.h"

namespace engine::game
{
  class AssetManagerInterface;
}

namespace chaingore
{
  class GameLevel;
  class SoulFlow;
  enum class Screen : std::uint8_t
  {
    Play,
    Inventory,
    Map,
    Defeat
  };
  inline constexpr float retryDelaySeconds = 2.25F;

  // Presentation only. All positions are derived from a published game tick.
  class Hud
  {
  public:
    explicit Hud( engine::game::AssetManagerInterface& assets );
    auto showLevelTitle( const std::string& name ) -> void;
    auto layout( glm::vec2 viewport, Screen screen, bool pad,
                 const GameLevel& game, const SoulFlow& souls, float dt,
                 float deathTime ) -> void;
    auto draw( engine::game::DrawInterface& renderer ) const -> void;
    auto drawMap( engine::game::DrawInterface& renderer,
                  const GameLevel& game ) const -> void;

  private:
    using Sprite = engine::game::Sprite;
    using Rectangle = engine::game::Rectangle;
    struct Bar
    {
      Rectangle m_track, m_fill;
    };

    auto place( engine::game::Rectangle& item, glm::vec2 origin,
                glm::vec2 size ) const -> void;
    auto meter( Bar& bar, glm::vec2 position, glm::vec2 size,
                float fraction ) const -> void;
    auto compass( const GameLevel& game, const SoulFlow& souls ) -> void;
    auto tanks( const GameLevel& game, float dt ) -> void;
    auto drawContents( engine::game::DrawInterface& renderer ) const -> void;
    auto counter( unsigned amount, glm::vec2 origin ) -> void;

    glm::vec2 m_area{};
    Screen m_screen{ Screen::Play };
    bool m_pad{};
    glm::vec2 m_previousPosition{};
    float m_slosh{};
    float m_elapsed{}, m_notice{}, m_woundPulse{}, m_victoryTime{};
    float m_titleTime{};
    engine::game::Text m_levelTitle, m_titleShadow;
    Rectangle m_titleRule;
    Sprite m_death, m_retry, m_victory, m_recovered;
    Rectangle m_shade, m_wound;
    Sprite m_vitals, m_panel, m_tool, m_pack, m_boss, m_gore, m_take, m_padTake,
        m_find, m_padFind;
    Sprite m_pulse, m_frame, m_arrow, m_closePad, m_focus;
    Bar m_health, m_stamina, m_enemy;
    std::array< Sprite, 2 > m_hands;
    std::array< Sprite, 6 > m_digits;
    std::array< Sprite, 3 > m_healthDigits, m_staminaDigits;
    std::array< std::shared_ptr< const engine::game::Texture >, 10 > m_numbers;
    engine::game::CameraView m_chart;
    engine::game::FilledArea m_fuel, m_oil;
  };
}  // namespace chaingore
