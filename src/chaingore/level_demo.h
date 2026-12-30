#pragma once

#include "engine/game_ext/trigger_message.h"

namespace engine::game
{
  class AssetManagerInterface;
}
namespace engine::game_ext
{
  class Level;
}

namespace chaingore
{
  struct PlayerInput;

  // Returns the player in this level. The input must outlive the level.
  [[nodiscard]] auto buildDemoLevel(
      engine::game_ext::Level& level,
      engine::game::AssetManagerInterface& assets, const PlayerInput& input )
      -> engine::game_ext::EntityId;
}  // namespace chaingore
