#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>

#include "engine/engine.h"
#include "engine/renderer_basic.h"
#include "game/game.h"

auto main() -> int
{
  try
  {
    static engine::Engine engine{ "assets" };

    engine.run( std::make_unique< game::Game >(),
                std::make_unique< engine::RendererBasic >() );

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
