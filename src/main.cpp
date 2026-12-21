#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>

#include "engine/engine.h"
#include "engine/renderer.h"
#include "game/game.h"

auto main() -> int
{
  try
  {
    static engine::Engine engine{ "assets" };
    // A concrete renderer will be supplied here once implemented.
    engine.run( std::make_unique< game::Game >(),
                std::unique_ptr< engine::Renderer >{} );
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
