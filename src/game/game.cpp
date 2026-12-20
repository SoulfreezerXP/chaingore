#include "game/game.h"

#include <glm/ext/vector_float2.hpp>

#include "engine/engine.h"
#include "engine/event_queue.h"
#include "engine/renderer.h"
#include "game/player.h"

namespace game
{
  auto Game::initialize( engine::Engine& engine ) -> void
  {
    m_engine = &engine;

    // Player
    // TODO: Create the player once model loading and ownership are agreed.
  }

  auto Game::update( double, engine::EventQueue& eventQueue ) -> void
  {
    engine::Event event{};
    while ( eventQueue.pop( event ) )
    {
      const bool pressed = event.m_action == engine::KeyAction::Pressed;
      if ( event.m_key == engine::Key::Escape && pressed )
      {
        m_engine->terminate();
      }
      else if ( event.m_key == engine::Key::ReleaseAll )
      {
        m_playerMovement = glm::vec2{ 0.0F };
      }
      else if ( event.m_key == engine::Key::Left )
      {
        m_playerMovement.x = pressed ? -1.0F : 0.0F;
      }
      else if ( event.m_key == engine::Key::Right )
      {
        m_playerMovement.x = pressed ? 1.0F : 0.0F;
      }
      else if ( event.m_key == engine::Key::Up )
      {
        m_playerMovement.y = pressed ? 1.0F : 0.0F;
      }
      else if ( event.m_key == engine::Key::Down )
      {
        m_playerMovement.y = pressed ? -1.0F : 0.0F;
      }
    }

    // Player
    if ( m_player != nullptr )
    {
      m_player->setWalkDirection( m_playerMovement );
    }
  }

  auto Game::draw( engine::Renderer& ) -> void
  {
  }

  auto Game::terminate() -> void
  {
    // Player
    m_player = nullptr;
    m_playerMovement = glm::vec2{ 0.0F };

    m_engine = nullptr;
  }
}  // namespace game
