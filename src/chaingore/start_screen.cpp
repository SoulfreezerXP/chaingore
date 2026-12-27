#include "chaingore/start_screen.h"

#include <algorithm>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float4.hpp>

#include "engine/game/asset_manager_interface.h"
#include "engine/game/event.h"
#include "engine/game/sprite.h"

namespace chaingore
{
  StartScreen::StartScreen( engine::game::AssetManagerInterface& assetManager )
  {
    m_backdrop.setColor( { .025F, .019F, .016F, 1 } );
    m_backdrop.setDimensions( { 1, 1, 0 } );
    m_title.setTexture( assetManager.loadTexture( "hud-title" ) );
    m_startButton.setTexture( assetManager.loadTexture( "hud-start" ) );
    m_settingsButton.setTexture( assetManager.loadTexture( "hud-settings" ) );
  }

  auto StartScreen::layout( glm::vec2 viewport ) -> void
  {
    if ( viewport == m_viewport )
      return;
    m_viewport = viewport;
    if ( viewport.x <= 0 || viewport.y <= 0 )
      return;

    constexpr glm::vec2 art{ 1672, 941 };
    const float scale = std::min( viewport.x / art.x, viewport.y / art.y );
    const auto offset = ( viewport - art * scale ) * .5F;
    const auto place = [ & ]( engine::game::Sprite& sprite, glm::vec2 origin,
                              glm::vec2 size ) -> void
    {
      sprite.setPosition( { ( offset + scale * origin ) / viewport, 0 } );
      sprite.setDimensions( { scale * size / viewport, 0 } );
    };
    place( m_title, {}, art );
    place( m_startButton, { 42, 596 }, { 444, 84 } );
    place( m_settingsButton, { 42, 680 }, { 444, 84 } );
    m_startButton.setColor( glm::vec4{ 1.F } );
  }

  auto StartScreen::handleInput( const engine::game::Event& event ) -> bool
  {
    using engine::game::EventType;
    using engine::game::Key;
    const bool pressed = event.m_action == engine::game::KeyAction::Pressed;
    if ( event.m_type == EventType::Keyboard )
      return pressed && event.m_key == Key::Enter;
    if ( !event.m_pointerPosition || m_viewport.x <= 0 || m_viewport.y <= 0 )
      return false;

    // Use the press position itself, even when there was no prior hover.
    // Exclude the transparent shadow around the steel plate.
    const auto point = *event.m_pointerPosition / m_viewport;
    const auto local = ( point - glm::vec2{ m_startButton.position() } ) /
                       glm::vec2{ m_startButton.dimensions() };
    const bool overStart = local.x >= .02F && local.x <= .98F &&
                           local.y >= .10F && local.y <= .89F;
    m_startButton.setColor( overStart ? glm::vec4{ 1.3F, 1.23F, 1.1F, 1.F }
                                      : glm::vec4{ 1.F } );
    return overStart && event.m_type == EventType::MouseButton &&
           event.m_key == Key::MouseLeft && pressed;
  }

  auto StartScreen::draw(
      engine::game::RenderSubmissionInterface& renderer ) const -> void
  {
    m_backdrop.draw( renderer );
    m_title.draw( renderer );
    m_startButton.draw( renderer );
    m_settingsButton.draw( renderer );
  }
}  // namespace chaingore
