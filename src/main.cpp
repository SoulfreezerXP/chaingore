#include <cstdlib>

#include "engine/engine.h"
#include "game/game.h"

auto main() -> int
{
  static engine::Engine engine{ "assets" };
  static game::Game game;
  engine.run( game );
  return EXIT_SUCCESS;
}
