#include <cstdlib>

#include "engine/engine.h"
#include "game/game.h"

auto main() -> int
{
  static engine::Engine engine;
  static game::Game game;
  engine.run( game );
  return EXIT_SUCCESS;
}
