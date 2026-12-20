#include <cstdlib>
#include <exception>
#include <iostream>

#include "engine/engine.h"
#include "game/game.h"

auto main() -> int
{
  try
  {
    static engine::Engine engine{ "assets" };
    static game::Game game;
    engine.run( game );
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
