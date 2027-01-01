#pragma once

#include <cstddef>
#include <glm/ext/vector_float2.hpp>
#include <string>
#include <string_view>
#include <vector>

#include "engine/game/event.h"
#include "engine/game/rectangle.h"
#include "engine/game/sprite.h"
#include "engine/game/text.h"
#include "level_loader.h"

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
    StartScreen( engine::game::AssetManagerInterface& assets,
                 std::string_view preferredFolder );
    [[nodiscard]] auto selectedFolder() const -> const std::string&
    {
      return m_levels.at( m_selected ).m_folder;
    }
    auto layout( glm::vec2 viewport, float progress = 0.F, float opacity = 1.F )
        -> void;
    auto setControlOpacity( float opacity ) -> void;
    auto read( engine::game::EventReaderInterface& events ) -> bool;
    auto draw( engine::game::DrawInterface& renderer, bool loading ) const
        -> void;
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
    auto select( std::size_t index ) -> void;
    auto changeLevel( bool forward ) -> void;
    std::vector< LevelEntry > m_levels;
    std::size_t m_selected{};
    engine::game::Rectangle m_frame, m_panel;
    engine::game::Text m_levelName, m_levelType, m_previous, m_next;
    glm::vec2 m_area{};
    engine::game::Rectangle m_backdrop, m_track, m_fill, m_tip;
    engine::game::Sprite m_art, m_keyboard, m_controller, m_disconnected,
        m_start, m_padStart, m_loading;
    engine::game::GamepadState m_pad;
    bool m_usePad{};
  };
}  // namespace chaingore
