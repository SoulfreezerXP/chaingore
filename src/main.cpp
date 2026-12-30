#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>

#include "engine/engine.h"
#include "engine/game/engine_tools_interface.h"
#include "engine/game/event.h"
#include "engine/game/event_reader_interface.h"
#include "engine/game/game_interface.h"
#include "engine/game/render_submission_interface.h"
#include "engine/game_ext/world.h"
#include "engine/renderer/renderer_interface.h"

namespace
{
  class EmptyGame final : public engine::game::GameInterface
  {
  public:
    auto initialize( engine::game::EngineToolsInterface& ) -> void override
    {
      m_world.add( {} );
      m_world.activateLevel( 0 );
    }

    auto update( engine::game::EngineToolsInterface&, double deltaTime,
                 engine::game::EventReaderInterface& events ) -> void override
    {
      // The event queue must be empty before the next tick.
      engine::game::Event event;
      while ( events.pop( event ) )
      {
      }
      m_world.update( deltaTime );
    }

    auto draw( const engine::game::EngineToolsInterface&,
               engine::game::RenderSubmissionInterface& ) const -> void override
    {
    }

    auto terminate() -> void override
    {
    }

  private:
    engine::game_ext::World m_world;
  };
}  // namespace

auto main() -> int
{
  try
  {
    static engine::Engine engine{ "assets" };

    engine.run( std::make_unique< EmptyGame >(),
                std::unique_ptr< engine::renderer::RendererInterface >{} );

    return EXIT_SUCCESS;
  }
  catch ( const std::exception& error )
  {
    std::cerr << error.what() << '\n';

    return EXIT_FAILURE;
  }
  catch ( ... )
  {
    return EXIT_FAILURE;
  }
}
