#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>

#include "engine/engine.h"
#include "renderer/renderer_rich.h"
#include "chaingore/chaingore.h"

auto main() -> int
{
  try
  {
    static engine::Engine engine{ "assets" };

    engine.run( std::make_unique< chaingore::ChainGore >(),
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
