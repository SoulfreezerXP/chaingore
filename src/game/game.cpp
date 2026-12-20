#include "game/game.h"

#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>

#include "engine/engine.h"
#include "engine/event_queue.h"
#include "engine/model_entity.h"

namespace game
{
  auto Game::initialize( engine::Engine& engine ) -> void
  {
    m_engine = &engine;
  }

  auto Game::update( double deltaTime, engine::EventQueue& eventQueue ) -> void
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
        m_movement = glm::vec3{ 0.0F };
      }
      else if ( event.m_key == engine::Key::Left )
      {
        m_movement.x = pressed ? -1.0F : 0.0F;
      }
      else if ( event.m_key == engine::Key::Right )
      {
        m_movement.x = pressed ? 1.0F : 0.0F;
      }
      else if ( event.m_key == engine::Key::Up )
      {
        m_movement.y = pressed ? 1.0F : 0.0F;
      }
      else if ( event.m_key == engine::Key::Down )
      {
        m_movement.y = pressed ? -1.0F : 0.0F;
      }
    }

    constexpr float walkSpeed = 4.0F;
    const auto length = glm::length( m_movement );
    if ( m_player != nullptr && length > 0.0F )
    {
      // Collision-aware movement is not exposed by the engine yet.
      m_player->setPosition( m_player->position() +
          m_movement / length * walkSpeed * static_cast< float >( deltaTime ) );
    }

    // A destruction action needs an engine hit query before calling destroy().
    m_level.update( deltaTime );
  }

  auto Game::draw( engine::Renderer& renderer ) -> void
  {
    m_level.draw( renderer );
  }

  auto Game::terminate() -> void
  {
    m_player = nullptr;
    m_movement = glm::vec3{ 0.0F };
    m_engine = nullptr;
  }
}  // namespace game
