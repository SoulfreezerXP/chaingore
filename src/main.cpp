#include "engine/Engine.h"
#include "game/Game.h"

auto main() -> int
{
  // Temporary lifetime bridge for the asynchronous browser loop.
  static engine::Engine engine;
  static game::Game game;

  engine.run( game );
  return 0;
}
