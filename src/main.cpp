#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>

#include "chaingore/chaingore.h"
#include "engine/engine.h"
#include "engine/game/event.h"
#include "renderer/renderer_rich.h"

auto main( int argc, char** argv ) -> int
{
  try
  {
    static engine::Engine engine{ "assets" };
    using engine::game::Key;
    engine.setDebugKeys( { .m_metrics = Key::F1,
                           .m_maximum = Key::F5,
                           .m_current = Key::F6,
                           .m_natural = Key::F7,
                           .m_mesh = Key::F8 } );

    engine.run( std::make_unique< chaingore::ChainGore >( argc > 1 ? argv[ 1 ]
                                                                   : "demo" ),
                std::make_unique< renderer::RendererRich >() );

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
