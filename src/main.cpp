#include <cstdlib>
#include <memory>

#include "engine/Engine.h"
#include "engine/OpenGLRenderer.h"
#include "game/Game.h"

auto main() -> int
{
  static game::Game game;
  if ( !game.loadAssets() ) return EXIT_FAILURE;
  static engine::Engine engine{
      std::make_unique<engine::OpenGLRenderer>( game.textures(), game.models(), game.surfaces() ) };
  engine.run( game );
  return EXIT_SUCCESS;
}
