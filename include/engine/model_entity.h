#pragma once

#include <memory>
#include <vector>

#include "engine/collidable.h"
#include "engine/collision_shape.h"
#include "engine/entity.h"
#include "engine/spatial_bounds.h"

namespace engine
{
  struct Material;
  struct Model;
  class Renderer;

  class ModelEntity : public Entity, public Collidable
  {
  public:
    explicit ModelEntity( std::shared_ptr< const Model > model );

    // Replaces the material of every mesh for this entity only.
    // Pass nullptr to restore the model's original materials.
    auto setMaterialOverride( std::shared_ptr< const Material > material )
        -> void;

    // TODO: Per-instance playback controls (clip, speed, loop, crossfade
    // duration).
    [[nodiscard]] auto visualBounds() const -> SpatialBounds override;
    [[nodiscard]] auto collisionShapes() const
        -> const std::vector< CollisionShape >& override;
    auto update( double deltaTime ) -> void override;
    auto draw( Renderer& renderer ) const -> void override;

  private:
    std::shared_ptr< const Model > m_model;
    std::shared_ptr< const Material > m_materialOverride;
  };
}  // namespace engine
