#pragma once

#include <glm/ext/vector_float3.hpp>
#include <optional>

#include "engine/entity.h"
#include "engine/spatial_bounds.h"

namespace engine
{
  class ModelEntity;
  class SpatialGrid;

  struct CollisionHit
  {
    EntityId m_entityId{};
    float m_fraction{};
    glm::vec3 m_normal{};
  };

  // Read-only collision queries. Level owns entities and spatial membership.
  class CollisionHandler
  {
  public:
    explicit CollisionHandler( const SpatialGrid& registry );

    [[nodiscard]] static auto bounds( const ModelEntity& entity )
        -> std::optional< SpatialBounds >;

    // First blocking contact along a translation, without changing position.
    // Fraction is in [0, 1]; rotation remains fixed during the sweep.
    [[nodiscard]] auto cast( const ModelEntity& source,
                             glm::vec3 displacement ) const
        -> std::optional< CollisionHit >;

  private:
    const SpatialGrid& m_registry;
  };
}  // namespace engine
