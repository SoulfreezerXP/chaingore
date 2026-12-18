#include <cstdlib>
#include <iostream>
#include <memory>

#include "engine/Engine.h"
#include "engine/OpenGLRenderer.h"
#include "game/Game.h"

auto main() -> int
{
  std::cout << "[startup] CPU asset loading begins\n" << std::flush;
  static game::Game game;
  if ( !game.loadAssets() ) return EXIT_FAILURE;
  std::cout << "[startup] CPU assets ready\n" << std::flush;
  static engine::Engine engine{
      std::make_unique<engine::OpenGLRenderer>( game.textures(), game.models(), game.surfaces() ) };
  engine.run( game );
  return EXIT_SUCCESS;
}
