#pragma once

#include <glm/ext/vector_float3.hpp>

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

  // Spawn the player and follow camera. The spawn point is at the feet.
  [[nodiscard]] auto addPlayer( engine::game_ext::Level& level,
                                engine::game::AssetManagerInterface& assets,
                                const PlayerInput& input, glm::vec3 spawn )
      -> engine::game_ext::EntityId;
}  // namespace chaingore
