#include <cstdlib>

#include "engine/Engine.h"
#include "game/Game.h"

auto main() -> int
{
  static engine::Engine engine;
  static game::Game game;
  engine.run( game );
  return EXIT_SUCCESS;
}
