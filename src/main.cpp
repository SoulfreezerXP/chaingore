#include <cstdlib>
#include <memory>
#include "engine/Engine.h"
#include "engine/OpenGLRenderer.h"
#include "game/Game.h"
#include "game/SceneAssets.h"

auto main() -> int
{
  static game::SceneAssets assets;
  if ( !assets.load() ) return EXIT_FAILURE;
  static engine::Engine engine{
      std::make_unique<engine::OpenGLRenderer>( assets.textures(), assets.models(), assets.surfaces() ) };
  static game::Game game{ assets.models() };
  engine.run( game );
  return EXIT_SUCCESS;
}
