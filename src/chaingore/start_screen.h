#pragma once

#include <glm/ext/vector_float2.hpp>

#include "engine/game/event.h"
#include "engine/game/rectangle.h"
#include "engine/game/sprite.h"

namespace engine::game
{
  class AssetManagerInterface;
  class EventReaderInterface;
}  // namespace engine::game

namespace chaingore
{
  class StartScreen
  {
  public:
    explicit StartScreen( engine::game::AssetManagerInterface& assets );
    auto layout( glm::vec2 viewport, float progress = 0.F, float opacity = 1.F )
        -> void;
    auto setControlOpacity( float opacity ) -> void;
    auto read( engine::game::EventReaderInterface& events ) -> bool;
    auto draw( engine::game::RenderSubmissionInterface& renderer,
               bool loading ) const -> void;
    [[nodiscard]] auto gamepad() const -> bool
    {
      return m_usePad;
    }
    [[nodiscard]] auto padState() const -> const engine::game::GamepadState&
    {
      return m_pad;
    }

  private:
    auto button( const engine::game::GamepadState& pad ) -> bool;
    auto pointer( glm::vec2 position, bool clicked ) -> bool;
    glm::vec2 m_area{};
    engine::game::Rectangle m_backdrop, m_track, m_fill, m_tip;
    engine::game::Sprite m_art, m_keyboard, m_controller, m_disconnected,
        m_start, m_padStart, m_loading;
    engine::game::GamepadState m_pad;
    bool m_usePad{};
  };
}  // namespace chaingore
