#pragma once

#include <map>
#include <utility>
#include <vector>

#include "engine/game/collision_mesh.h"
#include "engine/game/trigger_message.h"
#include "level_registry.h"

namespace engine::game
{
  // Local to one particle update. Segments covering the same grid cells
  // share the world boxes, but test their own path and ignored owner.
  struct SurfaceCache
  {
    struct Surface
    {
      LevelRegistry::Region m_bounds;
      OrientedBox m_box;
      EntityId m_owner;
      bool m_rotateWithEntity, m_receivesDecals;
    };
    using Range = std::pair< LevelRegistry::Cell, LevelRegistry::Cell >;
    std::map< Range, std::vector< Surface > > m_surfaces;
  };
}  // namespace engine::game
