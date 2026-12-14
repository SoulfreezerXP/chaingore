#include <memory>

#include "engine/Engine.h"
#include "engine/OpenGLRenderer.h"
#include "game/Game.h"

auto main() -> int
{
  static engine::Engine engine{ std::make_unique<engine::OpenGLRenderer>() };
  static game::Game game;

  engine.run( game );
  return 0;
}
